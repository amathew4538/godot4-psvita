#pragma once

#ifdef TOOLS_ENABLED

#include "core/io/file_access.h"
#include "core/os/os.h"
#include "editor/plugins/editor_plugin.h"

class Button;
class LineEdit;
class OptionButton;
class SpinBox;
class TextEdit;
class VBoxContainer;

class GritBuildPanel : public EditorPlugin {
	GDCLASS(GritBuildPanel, EditorPlugin)

	VBoxContainer *panel = nullptr;

	LineEdit *source_engine_path = nullptr;
	LineEdit *vitasdk_path = nullptr;
	LineEdit *vitagl_path = nullptr;

	OptionButton *platform = nullptr;
	OptionButton *target = nullptr;

	SpinBox *jobs = nullptr;

	Button *build_button = nullptr;
	Button *cancel_button = nullptr;

	TextEdit *build_log = nullptr;

	Ref<FileAccess> process_stdio;
	Ref<FileAccess> process_stderr;
	ProcessID process_pid = 0;

	void _on_build_pressed();
	void _on_cancel_pressed();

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
