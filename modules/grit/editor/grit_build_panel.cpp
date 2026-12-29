#ifdef TOOLS_ENABLED

#include "grit_build_panel.h"

#include "grit_export_plugin.h"

#include "core/config/project_settings.h"
#include "core/crypto/crypto_core.h"
#include "core/config/engine.h"
#include "core/io/dir_access.h"
#include "core/io/json.h"
#include "core/object/callable_mp.h"
#include "editor/editor_interface.h"
#include "editor/export/editor_export.h"
#include "editor/gui/editor_file_dialog.h"
#include "modules/zip/zip_packer.h"
#include "modules/zip/zip_reader.h"

#include "scene/gui/box_container.h"
#include "scene/gui/button.h"
#include "scene/gui/check_box.h"
#include "scene/gui/grid_container.h"
#include "scene/gui/label.h"
#include "scene/gui/line_edit.h"
#include "scene/gui/option_button.h"
#include "scene/gui/popup_menu.h"
#include "scene/gui/spin_box.h"
#include "scene/gui/text_edit.h"

GritBuildPanel::GritBuildPanel() {
	const int max_threads = OS::get_singleton()->get_processor_count();

	panel = memnew(VBoxContainer);
	panel->set_custom_minimum_size(Size2(200, 200));

	source_engine_path = memnew(LineEdit);
	source_engine_path->set_tooltip_text("Engine source folder (contains SConstruct)");
	vitasdk_path = memnew(LineEdit);
	vitasdk_path->set_tooltip_text("Blank: use the VITASDK variable");
	vitagl_path = memnew(LineEdit);
	vitagl_path->set_tooltip_text("Patched VitaGL folder");
	preset_list = memnew(OptionButton);
	preset_list->set_tooltip_text("Presets from Project > Export");
	preset_list->get_popup()->connect("about_to_popup", callable_mp(this, &GritBuildPanel::_refresh_presets));
	EditorExport::get_singleton()->connect("export_presets_updated", callable_mp(this, &GritBuildPanel::_refresh_presets));

	folder_dialog = memnew(EditorFileDialog);
	folder_dialog->set_file_mode(FileDialog::FILE_MODE_OPEN_DIR);
	folder_dialog->set_access(FileDialog::ACCESS_FILESYSTEM);
	folder_dialog->connect("dir_selected", callable_mp(this, &GritBuildPanel::_on_folder_selected));
	panel->add_child(folder_dialog);
	output_dir = memnew(LineEdit);
	output_dir->set_tooltip_text("Folder for the finished game, outside the project");

	target = memnew(OptionButton);
	target->add_item("template_release");
	target->add_item("template_debug");
	target->select(0);

	encrypt = memnew(CheckBox);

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

	GridContainer *grid = memnew(GridContainer);
	grid->set_columns(2);
	_add_path_row(grid, "Engine source", source_engine_path);
	_add_path_row(grid, "VitaSDK", vitasdk_path);
	_add_path_row(grid, "VitaGL", vitagl_path);
	_add_row(grid, "Export preset", preset_list);
	_add_path_row(grid, "Output folder", output_dir);
	_add_row(grid, "Build target", target);
	_add_row(grid, "Encrypt PCK", encrypt);
	_add_row(grid, "Build jobs", jobs);
	panel->add_child(grid);
	panel->add_child(build_button);
	panel->add_child(cancel_button);
	panel->add_child(build_log);

	add_control_to_bottom_panel(panel, "Grit");
	make_bottom_panel_item_visible(panel);
	_refresh_presets();
}

void GritBuildPanel::_refresh_presets() {
	const String selected = preset_list->get_selected() >= 0 ? preset_list->get_item_text(preset_list->get_selected()) : String();
	preset_list->clear();
	for (int i = 0; i < EditorExport::get_singleton()->get_export_preset_count(); i++) {
		const String name = EditorExport::get_singleton()->get_export_preset(i)->get_name();
		preset_list->add_item(name);
		if (name == selected) {
			preset_list->select(i);
		}
	}
}

void GritBuildPanel::_add_path_row(GridContainer *p_grid, const String &p_label, LineEdit *p_edit) {
	HBoxContainer *row = memnew(HBoxContainer);
	p_edit->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	row->add_child(p_edit);
	Button *browse = memnew(Button);
	browse->set_text("Browse...");
	browse->connect("pressed", callable_mp(this, &GritBuildPanel::_browse).bind(p_edit));
	row->add_child(browse);
	_add_row(p_grid, p_label, row);
}

void GritBuildPanel::_browse(LineEdit *p_edit) {
	browse_target = p_edit;
	folder_dialog->popup_file_dialog();
}

void GritBuildPanel::_on_folder_selected(const String &p_path) {
	if (browse_target) {
		browse_target->set_text(p_path);
	}
}

void GritBuildPanel::_add_row(GridContainer *p_grid, const String &p_label, Control *p_control) {
	Label *label = memnew(Label);
	label->set_text(p_label);
	p_grid->add_child(label);
	p_control->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	p_grid->add_child(p_control);
}

void GritBuildPanel::_on_build_pressed() {
	if (stage != STAGE_IDLE) {
		return;
	}
	build_log->set_text("");

	preset = preset_list->get_selected() >= 0 ? preset_list->get_item_text(preset_list->get_selected()) : String();
	engine = source_engine_path->get_text().strip_edges();
	output = output_dir->get_text().strip_edges();
	const String selected_target = target->get_item_text(target->get_selected());

	if (!FileAccess::exists(engine.path_join("SConstruct"))) {
		_append_log("No SConstruct found in the engine source folder.\n");
		return;
	}
	if (!output.is_absolute_path() || DirAccess::make_dir_recursive_absolute(output) != OK) {
		_append_log("Set the output folder to a full path.\n");
		return;
	}

	Ref<EditorExportPreset> export_preset;
	for (int i = 0; i < EditorExport::get_singleton()->get_export_preset_count(); i++) {
		if (EditorExport::get_singleton()->get_export_preset(i)->get_name() == preset) {
			export_preset = EditorExport::get_singleton()->get_export_preset(i);
		}
	}
	if (export_preset.is_null()) {
		_append_log("Pick an export preset.\n");
		return;
	}

	const String platform_name = export_preset->get_platform()->get_name();
	vita = platform_name == "PS Vita";
	macos = platform_name == "macOS";
	debug = selected_target == "template_debug";
	mac_archs.clear();
	String scons_platform;
	if (vita) {
		scons_platform = "vita";
	} else if (platform_name == "Windows Desktop") {
		scons_platform = "windows";
	} else if (platform_name == "Linux") {
		scons_platform = "linuxbsd";
	} else if (platform_name == "macOS") {
		scons_platform = "macos";
	} else {
		_append_log("Unsupported export platform: " + platform_name + "\n");
		return;
	}

	scons_args.clear();
	scons_args.push_back("-C");
	scons_args.push_back(engine);
	scons_args.push_back("platform=" + scons_platform);
	scons_args.push_back("target=" + selected_target);
	scons_args.push_back("-j" + itos((int)jobs->get_value()));

	if (vita) {
		if (selected_target != "template_release") {
			_append_log("The Vita exporter only supports template_release.\n");
			return;
		}
		const String vitasdk = vitasdk_path->get_text().strip_edges();
		if (!vitasdk.is_empty()) {
			OS::get_singleton()->set_environment("VITASDK", vitasdk);
		} else if (OS::get_singleton()->get_environment("VITASDK").is_empty()) {
			_append_log("Set the VitaSDK path.\n");
			return;
		}

		template_zip = ProjectSettings::get_singleton()->globalize_path(export_preset->get("custom_template/release"));
		Ref<ZIPReader> zip;
		zip.instantiate();
		if (template_zip.is_empty() || zip->open(template_zip) != OK) {
			_append_log("Set Custom Template / Release in the preset to a copy of vita_release.zip.\n");
			return;
		}

		gxm3d = zip->file_exists("gxm3d.cfg", true);
		zip->close();

		scons_args.push_back("arch=arm32");
		scons_args.push_back("optimize=size");
		scons_args.push_back("disable_path_overrides=no");
		scons_args.push_back("vita_shared=yes");
		scons_args.push_back("module_godotsteam_enabled=no"); // No Steamworks for Vita.
		scons_args.push_back(String("vita_gxm3d=") + (gxm3d ? "yes" : "no"));
		scons_args.push_back("vita_gl_root=" + vitagl_path->get_text().strip_edges());
	}

	if (macos) {
		template_zip = ProjectSettings::get_singleton()->globalize_path(export_preset->get(debug ? "custom_template/debug" : "custom_template/release"));
		if (!template_zip.ends_with(".zip")) {
			_append_log("Set the preset's custom template for this target to a .zip path, such as " + output.path_join("macos.zip") + "\n");
			return;
		}
		const String arch = export_preset->get("binary_format/architecture");
		if (arch != "arm64") {
			mac_archs.push_back("x86_64");
		}
		if (arch != "x86_64") {
			mac_archs.push_back("arm64");
		}
		// A stale bundle must not be picked up if this build makes none.
		DirAccess::remove_absolute(engine.path_join("bin/godot_macos.zip"));
	}

	if (encrypt->is_pressed()) {
		if (!export_preset->get_enc_pck() || export_preset->get_enc_in_filters_str().is_empty()) {
			_append_log("In the preset's Encryption tab, enable Encrypt Exported PCK and set the include filter to *\n");
			return;
		}
		if (vita && String(export_preset->get("data/package_format")) != "PCK") {
			_append_log("Encryption needs the preset's data/package_format set to PCK.\n");
			return;
		}
		if (!_setup_encryption()) {
			return;
		}
	} else if (export_preset->get_enc_pck()) {
		_append_log("The preset encrypts the PCK. Tick Encrypt PCK, or turn it off in the preset.\n");
		return;
	}

	EditorInterface::get_singleton()->save_all_scenes();

	// Remove old output, so a failed export cannot pass as a fresh one.
	const String generated = ProjectSettings::get_singleton()->globalize_path(
			GLOBAL_GET(GritExportPlugin::SETTING_GENERATED_DIRECTORY));
	DirAccess::remove_absolute(generated.path_join("grit_registry.gen.cpp"));
	scons_args.push_back("grit_generated=" + generated);

	stage = STAGE_EXPORT;
	build_button->set_disabled(true);
	cancel_button->set_disabled(false);
	if (!_run_export(false)) {
		_finish_build("Build failed.");
	}
}

bool GritBuildPanel::_run(const String &p_program, const List<String> &p_args) {
	const Dictionary process = OS::get_singleton()->execute_with_pipe(p_program, p_args, false);
	if (process.is_empty()) {
		_append_log("Failed to launch " + p_program + ".\n");
		return false;
	}
	process_stdio = process["stdio"];
	process_stderr = process["stderr"];
	process_pid = process["pid"];
	set_process_internal(true);
	return true;
}

bool GritBuildPanel::_run_scons() {
	List<String> args;
	for (const String &arg : scons_args) {
		args.push_back(arg);
	}
	if (macos) {
		args.push_back("arch=" + mac_archs.front()->get());
		mac_archs.pop_front();
		if (mac_archs.is_empty()) {
			args.push_back("generate_bundle=yes"); // Merges the binaries into a .app zip.
		}
	}
	return _run("scons", args);
}

bool GritBuildPanel::_run_export(bool p_package) {
	List<String> args;
	args.push_back("--headless");
	args.push_back("--path");
	args.push_back(ProjectSettings::get_singleton()->get_resource_path());
	// Vita and macOS exporters write the whole game; the first pass only needs to generate code.
	const bool full = vita || (macos && p_package);
	args.push_back(!full ? "--export-pack" : (debug ? "--export-debug" : "--export-release"));
	args.push_back(preset);
	args.push_back(output.path_join(vita ? "game.vpk" : (full ? "game.app" : "game.pck")));
	_append_log("Exporting the project...\n");
	return _run(OS::get_singleton()->get_executable_path(), args);
}

void GritBuildPanel::_advance(int p_exit_code) {
	if (p_exit_code != 0 || build_log->get_text().contains("native code generation failed")) {
		_finish_build("Build failed. Exit code: " + itos(p_exit_code));
		return;
	}

	const String runtime = engine.path_join(gxm3d && vita ? "bin/libgodot_gxm3d.so" : "bin/libgodot.so");
	const String stripped = output.path_join("libgodot.so");

	switch (stage) {
		case STAGE_EXPORT: {
			stage = STAGE_BUILD;
			_append_log("\nBuilding the export template...\n");
			if (!_run_scons()) {
				_finish_build("Build failed.");
			}
		} break;

		case STAGE_BUILD: {
			if (macos) {
				if (!mac_archs.is_empty()) {
					if (!_run_scons()) {
						_finish_build("Build failed.");
					}
					return;
				}
				if (DirAccess::copy_absolute(engine.path_join("bin/godot_macos.zip"), template_zip) != OK) {
					_finish_build("Could not copy bin/godot_macos.zip to " + template_zip);
					return;
				}
				DirAccess::remove_absolute(output.path_join("game.pck"));
				stage = STAGE_PACKAGE;
				if (!_run_export(true)) {
					_finish_build("Build failed.");
				}
				return;
			}
			if (vita) {
				stage = STAGE_STRIP;
				List<String> args;
				args.push_back("--strip-unneeded");
				args.push_back("-o");
				args.push_back(stripped);
				args.push_back(runtime);
				const String vitasdk = OS::get_singleton()->get_environment("VITASDK");
				if (!_run(vitasdk.path_join("bin/arm-vita-eabi-strip"), args)) {
					_finish_build("Build failed.");
				}
				return;
			}
			const String target_name = target->get_item_text(target->get_selected());
			String platform_arg;
			for (const String &arg : scons_args) {
				if (arg.begins_with("platform=")) {
					platform_arg = arg.get_slice("=", 1);
				}
			}
			const String suffix = platform_arg == "windows" ? ".exe" : "";
			const String binary = engine.path_join("bin/godot." + platform_arg + "." + target_name + "." + Engine::get_singleton()->get_architecture_name() + suffix);
			const String installed = output.path_join("game" + suffix);
			if (DirAccess::copy_absolute(binary, installed, 0755) != OK) {
				_finish_build("Could not copy " + binary);
				return;
			}
			_finish_build("Game ready in " + output);
		} break;

		case STAGE_STRIP: {
			if (!_patch_template(stripped)) {
				_finish_build("Could not update " + template_zip);
				return;
			}
			stage = STAGE_PACKAGE;
			if (!_run_export(true)) {
				_finish_build("Build failed.");
			}
		} break;

		case STAGE_PACKAGE: {
			_finish_build((vita ? "VPK" : "App") + String(" ready in ") + output);
		} break;

		default:
			break;
	}
}

bool GritBuildPanel::_setup_encryption() {
	const String variable = "SCRIPT_AES256_ENCRYPTION_KEY";
	const String env_file = "res://.env";
	String key = OS::get_singleton()->get_environment(variable);

	if (key.is_empty() && FileAccess::exists(env_file)) {
		for (const String &line : FileAccess::get_file_as_string(env_file).split("\n")) {
			if (line.get_slice("=", 0).strip_edges() == variable) {
				key = line.get_slice("=", 1).strip_edges();
			}
		}
	}

	if (key.is_empty()) {
		uint8_t bytes[32];
		if (CryptoCore::generate_random(bytes, 32) != OK) {
			_append_log("Could not generate an encryption key.\n");
			return false;
		}
		key = String::hex_encode_buffer(bytes, 32);

		String contents = FileAccess::exists(env_file) ? FileAccess::get_file_as_string(env_file) : String();
		if (!contents.is_empty() && !contents.ends_with("\n")) {
			contents += "\n";
		}
		Ref<FileAccess> file = FileAccess::open(env_file, FileAccess::WRITE);
		if (file.is_null()) {
			_append_log("Could not write .env\n");
			return false;
		}
		file->store_string(contents + variable + "=" + key + "\n");
		_append_log("New encryption key saved in the project's .env file. Keep it out of git.\n");
	}

	if (key.length() != 64 || !key.is_valid_hex_number(false)) {
		_append_log("The encryption key is not 64 hexadecimal characters.\n");
		return false;
	}

	OS::get_singleton()->set_environment(variable, key);
	OS::get_singleton()->set_environment("GODOT_SCRIPT_ENCRYPTION_KEY", key);
	key_set = true;
	return true;
}

bool GritBuildPanel::_patch_template(const String &p_runtime) {
	const Vector<uint8_t> runtime = FileAccess::get_file_as_bytes(p_runtime);
	if (runtime.is_empty()) {
		return false;
	}
	unsigned char hash[32];
	CryptoCore::sha256(runtime.ptr(), runtime.size(), hash);

	Ref<ZIPReader> reader;
	reader.instantiate();
	if (reader->open(template_zip) != OK) {
		return false;
	}
	const String old_manifest = String::utf8((const char *)reader->read_file("vita-template.json", true).ptr(), reader->read_file("vita-template.json", true).size());
	const Dictionary parsed = JSON::parse_string(old_manifest);
	const Dictionary hashes = parsed.get("sha256", Dictionary());
	const String old_hash = hashes.get("libgodot.so", "");
	if (old_hash.is_empty()) {
		return false;
	}
	const String manifest = old_manifest.replace(old_hash, String::hex_encode_buffer(hash, 32));

	const String temporary = template_zip + ".tmp";
	Ref<ZIPPacker> writer;
	writer.instantiate();
	if (writer->open(temporary, ZIPPacker::APPEND_CREATE) != OK) {
		return false;
	}
	bool ok = true;
	for (const String &name : reader->get_files()) {
		Vector<uint8_t> data;
		if (name == "libgodot.so") {
			data = runtime;
		} else if (name == "vita-template.json") {
			data = manifest.to_utf8_buffer();
		} else {
			data = reader->read_file(name, true);
		}
		ok = ok && writer->start_file(name) == OK && writer->write_file(data) == OK && writer->close_file() == OK;
	}
	ok = writer->close() == OK && ok;
	reader->close();
	return ok && DirAccess::rename_absolute(temporary, template_zip) == OK;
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
		process_pid = 0;
		set_process_internal(false);
		_advance(exit_code);
	}
}

void GritBuildPanel::_finish_build(const String &p_message) {
	_append_log("\n" + p_message + "\n");
	process_stdio.unref();
	process_stderr.unref();
	process_pid = 0;
	set_process_internal(false);
	stage = STAGE_IDLE;
	if (key_set) {
		OS::get_singleton()->unset_environment("SCRIPT_AES256_ENCRYPTION_KEY");
		OS::get_singleton()->unset_environment("GODOT_SCRIPT_ENCRYPTION_KEY");
		key_set = false;
	}
	build_button->set_disabled(false);
	cancel_button->set_disabled(true);
}

void GritBuildPanel::_kill_build() {
	if (process_pid != 0 && OS::get_singleton()->is_process_running(process_pid)) {
		OS::get_singleton()->kill(process_pid);
	}
}

void GritBuildPanel::_on_cancel_pressed() {
	if (stage == STAGE_IDLE) {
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
