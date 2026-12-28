#ifdef TOOLS_ENABLED

#include "grit_build_panel.h"

#include "grit_export_plugin.h"

#include "core/config/project_settings.h"
#include "core/object/callable_mp.h"

#include "scene/gui/box_container.h"
#include "scene/gui/button.h"
#include "scene/gui/line_edit.h"
#include "scene/gui/option_button.h"
#include "scene/gui/spin_box.h"
#include "scene/gui/text_edit.h"

GritBuildPanel::GritBuildPanel() {
	const int max_threads = OS::get_singleton()->get_processor_count();

	panel = memnew(VBoxContainer);
	panel->set_custom_minimum_size(Size2(200, 200));

	source_engine_path = memnew(LineEdit);
	source_engine_path->set_tooltip_text("Engine source folder (contains SConstruct)");
	vitasdk_path = memnew(LineEdit);
	vitasdk_path->set_tooltip_text("VitaSDK path (blank: use VITASDK variable)");
	vitagl_path = memnew(LineEdit);
	vitagl_path->set_tooltip_text("Patched VitaGL folder");

	platform = memnew(OptionButton);
	platform->add_item("windows");
	platform->add_item("macos");
	platform->add_item("linuxbsd");
	platform->add_item("vita");
	platform->select(3);

	target = memnew(OptionButton);
	target->add_item("template_release");
	target->add_item("template_debug");
	target->add_item("editor");
	target->select(0);

	jobs = memnew(SpinBox);
	jobs->set_min(1);
	jobs->set_max(max_threads);
	jobs->set_step(1);
	jobs->set_value(max_threads);
	jobs->set_suffix("threads");

	build_button = memnew(Button);
	build_button->set_text("Build Game");
	build_button->connect("pressed", callable_mp(this, &GritBuildPanel::_on_build_pressed));

	cancel_button = memnew(Button);
	cancel_button->set_text("Cancel Build");
	cancel_button->set_disabled(true);
	cancel_button->connect("pressed", callable_mp(this, &GritBuildPanel::_on_cancel_pressed));

	build_log = memnew(TextEdit);
	build_log->set_editable(false);
	build_log->set_v_size_flags(Control::SIZE_EXPAND_FILL);

	panel->add_child(source_engine_path);
	panel->add_child(vitasdk_path);
	panel->add_child(vitagl_path);
	panel->add_child(platform);
	panel->add_child(target);
	panel->add_child(jobs);
	panel->add_child(build_button);
	panel->add_child(cancel_button);
	panel->add_child(build_log);

	add_control_to_bottom_panel(panel, "Grit");
	make_bottom_panel_item_visible(panel);
}

void GritBuildPanel::_on_build_pressed() {
	if (process_pid != 0) {
		return;
	}
	build_log->set_text("");

	const String selected_platform = platform->get_item_text(platform->get_selected());
	const String selected_target = target->get_item_text(target->get_selected());
	const String engine = source_engine_path->get_text().strip_edges();

	if (!FileAccess::exists(engine.path_join("SConstruct"))) {
		_append_log("No SConstruct found in the engine source folder.\n");
		return;
	}

	List<String> args;
	args.push_back("-C");
	args.push_back(engine);
	args.push_back("platform=" + selected_platform);
	args.push_back("target=" + selected_target);
	args.push_back("-j" + itos((int)jobs->get_value()));

	if (selected_target != "editor") {
		const String generated = ProjectSettings::get_singleton()->globalize_path(
				GLOBAL_GET(GritExportPlugin::SETTING_GENERATED_DIRECTORY));
		if (!FileAccess::exists(generated.path_join("grit_registry.gen.cpp"))) {
			_append_log("No generated code in " + generated + ". Export the project first.\n");
			return;
		}
		args.push_back("grit_generated=" + generated);
	}

	if (selected_platform == "vita") {
		if (selected_target == "editor") {
			_append_log("The editor can't be built for Vita. Pick a template target.\n");
			return;
		}
		const String vitasdk = vitasdk_path->get_text().strip_edges();
		if (!vitasdk.is_empty()) {
			OS::get_singleton()->set_environment("VITASDK", vitasdk);
		} else if (OS::get_singleton()->get_environment("VITASDK").is_empty()) {
			_append_log("Set the VitaSDK path.\n");
			return;
		}
		args.push_back("arch=arm32");
		args.push_back("vita_shared=yes");
		args.push_back("vita_gl_root=" + vitagl_path->get_text().strip_edges());
	}

	const Dictionary process = OS::get_singleton()->execute_with_pipe("scons", args, false);
	if (process.is_empty()) {
		_append_log("Failed to launch SCons.\n");
		return;
	}

	process_stdio = process["stdio"];
	process_stderr = process["stderr"];
	process_pid = process["pid"];

	build_button->set_disabled(true);
	cancel_button->set_disabled(false);
	set_process_internal(true);
}

void GritBuildPanel::_append_log(const String &p_text) {
	const int last_line = build_log->get_line_count() - 1;
	build_log->insert_text(p_text, last_line, build_log->get_line(last_line).length());
	build_log->set_v_scroll(build_log->get_line_count());
}

void GritBuildPanel::_drain_pipe(const Ref<FileAccess> &p_pipe, const String &p_prefix) {
	if (p_pipe.is_null() || !p_pipe->is_open()) {
		return;
	}
	const int64_t available = p_pipe->get_length();
	if (available <= 0) {
		return;
	}
	const PackedByteArray data = p_pipe->get_buffer(available);
	if (!data.is_empty()) {
		_append_log(p_prefix + String::utf8((const char *)data.ptr(), data.size()));
	}
}

void GritBuildPanel::_poll_build() {
	if (process_pid == 0) {
		return;
	}
	const bool running = OS::get_singleton()->is_process_running(process_pid);
	_drain_pipe(process_stdio, "");
	_drain_pipe(process_stderr, "[ERR] ");
	if (!running) {
		const int exit_code = OS::get_singleton()->get_process_exit_code(process_pid);
		_finish_build("Build finished. Exit code: " + itos(exit_code));
	}
}

void GritBuildPanel::_finish_build(const String &p_message) {
	_append_log("\n" + p_message + "\n");
	process_stdio.unref();
	process_stderr.unref();
	process_pid = 0;
	set_process_internal(false);
	build_button->set_disabled(false);
	cancel_button->set_disabled(true);
}

void GritBuildPanel::_kill_build() {
	if (process_pid != 0 && OS::get_singleton()->is_process_running(process_pid)) {
		OS::get_singleton()->kill(process_pid);
	}
}

void GritBuildPanel::_on_cancel_pressed() {
	if (process_pid == 0) {
		return;
	}
	_kill_build();
	_finish_build("Build canceled.");
}

void GritBuildPanel::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_INTERNAL_PROCESS: {
			_poll_build();
		} break;

		case NOTIFICATION_EXIT_TREE: {
			_kill_build();
		} break;
	}
}

#endif
