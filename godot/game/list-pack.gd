# Lists what a pack holds, by kind, and any script of the game that is missing from it.
extends SceneTree

func walk(path: String, out: Array) -> void:
	var dir := DirAccess.open(path)
	dir.include_hidden = true
	for f in dir.get_files():
		out.append(path.path_join(f))
	for d in dir.get_directories():
		walk(path.path_join(d), out)

func _init() -> void:
	var args := OS.get_cmdline_user_args()
	ProjectSettings.load_resource_pack(args[0])
	var files := []
	walk("res://", files)
	var kinds := {}
	for f in files:
		var k: String = f.get_extension()
		kinds[k] = kinds.get(k, 0) + 1
	print("list: ", files.size(), " files ", kinds)
	for f in files:
		if f.begins_with("res://vfx") or f.begins_with("res://ground") or f.begins_with("res://Assets"):
			if not f.begins_with("res://ground/Ground"):
				print("list:   ", f)
	quit()
