# Packs the C# test scene: the files as they are. The template reads text scenes, and finds a C# script by its path in
# the compiled assembly (the file only has to exist).
extends SceneTree

func _init() -> void:
	var packer := PCKPacker.new()
	var out := OS.get_cmdline_user_args()[0]
	var from := OS.get_cmdline_user_args()[1]
	var ok := packer.pck_start(out)
	for name in ["project.godot", "main.tscn", "Main.cs"]:
		ok |= packer.add_file("res://" + name, from.path_join(name))
	ok |= packer.flush()
	print("pack: ", out, " result ", ok)
	quit(ok)
