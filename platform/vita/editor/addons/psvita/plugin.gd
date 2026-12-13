@tool
extends EditorPlugin

const VitaPlatform = preload("platform.gd")
const DefaultsInspector = preload("defaults_inspector.gd")

const DOMAIN_NAME := &"addons/psvita"
const TRANSLATION_DIR := "res://addons/psvita/translations"

var platform: EditorExportPlatformExtension
var defaults_inspector: EditorInspectorPlugin
var trophy_panel: Control

func _enter_tree() -> void:
	_load_plugin_translations()

	if ClassDB.class_exists("VitaExportEditorPlugin"):
		return # The integrated editor already registers the platform globally.

	platform = VitaPlatform.new()
	add_export_platform(platform)
	defaults_inspector = DefaultsInspector.new()
	add_inspector_plugin(defaults_inspector)
	trophy_panel = preload("trophy_panel.gd").new()

	# Troféus PS Vita
	add_control_to_bottom_panel(trophy_panel, _t("PS Vita Trophies"))

func _exit_tree() -> void:
	if trophy_panel != null:
		remove_control_from_bottom_panel(trophy_panel)
		trophy_panel.queue_free()
	trophy_panel = null
	if defaults_inspector != null:
		remove_inspector_plugin(defaults_inspector)
	defaults_inspector = null
	if platform != null:
		remove_export_platform(platform)
	platform = null

func _load_plugin_translations() -> void:
	var domain := TranslationServer.get_or_add_domain(DOMAIN_NAME)
	if not DirAccess.dir_exists_absolute(TRANSLATION_DIR):
		return
	for file_name in DirAccess.get_files_at(TRANSLATION_DIR):
		if file_name.ends_with(".translation") or file_name.ends_with(".po"):
			var res := ResourceLoader.load(TRANSLATION_DIR.path_join(file_name)) as Translation
			if res != null:
				domain.add_translation(res)

static func _t(message: String) -> String:
	var domain := TranslationServer.get_or_add_domain(&"addons/psvita")
	var translated := String(domain.translate(StringName(message)))
	return translated if not translated.is_empty() else message
