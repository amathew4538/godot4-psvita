#pragma once

#ifdef TOOLS_ENABLED

#include "core/io/file_access.h"
#include "core/os/os.h"
#include "editor/plugins/editor_plugin.h"

class Button;
class CheckBox;
class EditorFileDialog;
class Control;
class GridContainer;
class LineEdit;
class OptionButton;
class SpinBox;
class TextEdit;
class VBoxContainer;

class GritBuildPanel : public EditorPlugin {
	GDCLASS(GritBuildPanel, EditorPlugin)

	enum Stage {
		STAGE_IDLE,
		STAGE_EXPORT, // Generates the C++.
		STAGE_BUILD,
		STAGE_STRIP, // Vita only.
		STAGE_PACKAGE, // Vita and macOS: export again with the new template.
	};

	VBoxContainer *panel = nullptr;

	LineEdit *source_engine_path = nullptr;
	LineEdit *vitasdk_path = nullptr;
	LineEdit *vitagl_path = nullptr;
	OptionButton *preset_list = nullptr;
	EditorFileDialog *folder_dialog = nullptr;
	LineEdit *browse_target = nullptr;
	LineEdit *output_dir = nullptr;

	OptionButton *target = nullptr;
	CheckBox *encrypt = nullptr;
	SpinBox *jobs = nullptr;

	// Settings captured when a build starts, so edits during a build have no effect.
	Stage stage = STAGE_IDLE;
	bool vita = false;
	bool macos = false;
	bool debug = false;
	List<String> mac_archs; // Architectures still to build.
	bool gxm3d = false;
	bool key_set = false;
	String preset;
	String engine;
	String output;
	String template_zip;
	List<String> scons_args;

	Button *build_button = nullptr;
	Button *cancel_button = nullptr;

	TextEdit *build_log = nullptr;

	Ref<FileAccess> process_stdio;
	Ref<FileAccess> process_stderr;
	ProcessID process_pid = 0;

	void _on_build_pressed();
	void _on_cancel_pressed();

	void _add_row(GridContainer *p_grid, const String &p_label, Control *p_control);
	bool _run(const String &p_program, const List<String> &p_args);
	bool _run_export(bool p_package);
	bool _run_scons();
	void _refresh_presets();
	void _add_path_row(GridContainer *p_grid, const String &p_label, LineEdit *p_edit);
	void _browse(LineEdit *p_edit);
	void _on_folder_selected(const String &p_path);
	void _advance(int p_exit_code);
	bool _setup_encryption();
	bool _patch_template(const String &p_runtime);
	void _append_log(const String &p_text);
	void _drain_pipe(const Ref<FileAccess> &p_pipe, const String &p_prefix);
	void _poll_build();
	void _finish_build(const String &p_message);
	void _kill_build();

protected:
	void _notification(int p_what);

public:
	GritBuildPanel();
};

#endif
