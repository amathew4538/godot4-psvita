@tool
extends EditorInspectorPlugin

const VitaPlatform = preload("platform.gd")
const DEFAULT_DIR = "res://addons/psvita/defaults"

func _can_handle(object: Object) -> bool:
	return object is EditorExportPreset and object.has("custom_template/release") and object.has("assets/icon_128x128")

func _parse_begin(object: Object) -> void:
	var prepare := Button.new()
	# Preparar configurações para PS Vita
	prepare.text = _t("Prepare settings for PS Vita")
	# Configura Compatibility, 960 x 544 e dois workers apenas para a exportação Vita.
	prepare.tooltip_text = _t("Compatibility configuration: 960 x 544 and only two workers for Vita export.")

	prepare.pressed.connect(func():
		var settings := {
			"rendering/renderer/rendering_method.Vita": "gl_compatibility",
			"rendering/renderer/rendering_method.mobile.Vita": "gl_compatibility",
			"display/window/size/viewport_width.Vita": 960,
			"display/window/size/viewport_height.Vita": 544,
			"threading/worker_pool/max_threads.Vita": 2,
		}
		for key in settings:
			ProjectSettings.set_setting(key, settings[key])
		if ProjectSettings.save() != OK:
			# Não foi possível salvar as configurações Vita.
			push_error(_t("Unable to save Vita settings."))
		object.notify_property_list_changed())

	add_custom_control(prepare)
	var button := Button.new()

	# Aplicar padrão PS Vita
	button.text = _t("Apply PS Vita standard")

	# Preenche Release, Icon, Background e Startup com o template e as imagens padrão incluídas.
	button.tooltip_text = _t("Populate Release, Icon, Background, and Startup using the provided template and default images.")

	button.pressed.connect(_apply.bind(object, button))
	add_custom_control(button)
	var reference := LinkButton.new()

	# Ver modelos e prévias no PSDevWiki
	reference.text = _t("View templates and previews on PSDevWiki")

	reference.uri = "https://www.psdevwiki.com/vita/Template.xml"
	add_custom_control(reference)
	var previews := VBoxContainer.new()
	var toggle := Button.new()

	# Mostrar prévias dos modelos
	toggle.text = _t("Show model previews")

	previews.add_child(toggle)
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_AUTO
	scroll.vertical_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	scroll.custom_minimum_size.y = 100 * EditorInterface.get_editor_scale()
	scroll.visible = false
	previews.add_child(scroll)
	var row := HBoxContainer.new()
	scroll.add_child(row)
	toggle.pressed.connect(func(): scroll.visible = not scroll.visible)
	for style in VitaPlatform.LIVEAREA_STYLES:
		var choice := Button.new()
		choice.text = style

		# Selecionar — referência PSDevWiki
		choice.tooltip_text = _t("Select {style} — PSDevWiki reference").format({"style": style})

		var image := Image.load_from_file("res://addons/psvita/previews/psdevwiki_frames_layout_%s.jpg" % style)
		if image != null:
			choice.icon = ImageTexture.create_from_image(image)
		choice.pressed.connect(func():
			object.set("livearea/style", style)
			object.notify_property_list_changed())
		row.add_child(choice)
	add_custom_control(previews)

static func apply_defaults(preset: EditorExportPreset) -> String:
	# Select the bundled files; never extract over user-supplied defaults.
	if not FileAccess.file_exists(VitaPlatform.TEMPLATE):

		# Template padrão não encontrado:
		return _t("Default template not found: ") + VitaPlatform.TEMPLATE

	for key in VitaPlatform.ASSETS:
		var error := VitaPlatform.validate_asset(VitaPlatform.default_asset_path(key), VitaPlatform.ASSETS[key][1])
		if not error.is_empty():
			return error
	preset.set("custom_template/release", VitaPlatform.TEMPLATE)
	preset.set("livearea/style", "a5")
	for key in VitaPlatform.ASSETS:
		preset.set(key, VitaPlatform.default_asset_path(key))
	preset.notify_property_list_changed()
	return ""

func _apply(preset: EditorExportPreset, button: Button) -> void:
	var error := apply_defaults(preset)
	if error.is_empty():
		EditorInterface.get_resource_filesystem().scan()

		# PSVita: padrão aplicado a Release, Icon, Background e Startup.
		print(_t("PSVita: standard applied to Release, Icon, Background, and Startup."))

	else:

		# Falha ao aplicar padrão — veja a saída
		button.text = _t("Failed to apply pattern — see output")

		push_error(error)

static func _t(message: String) -> String:
	var domain := TranslationServer.get_or_add_domain(&"addons/psvita")
	var translated := String(domain.translate(StringName(message)))
	return translated if not translated.is_empty() else message
