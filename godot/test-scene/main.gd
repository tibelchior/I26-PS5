extends Node3D
# Stage G2: the DualSense moves the Forward+ scene and sound plays.
# Plays "left" then "right" at the start, hums all the time (R2 and L2 change the pitch), and reacts to the pad.
# OPTIONS quits; it also quits by itself after 90 s. Prints what the pad did, for the log.

const LIMIT := 90.0
const RATE := 48000

var spinner := Node3D.new()
var player := MeshInstance3D.new()
var camera := Camera3D.new()
var label := Label.new()
var hum := AudioStreamPlayer.new()
var beeps := AudioStreamPlayer.new()
var left_beep: AudioStreamWAV
var right_beep: AudioStreamWAV
var both_beep: AudioStreamWAV
var time := 0.0
var second := 0
var orbit := 0.0
var height := 5.0
var announced := ""
var peaks := {"left stick": 0.0, "right stick": 0.0, "L2": 0.0, "R2": 0.0}

func material(colour: Color, metallic: float, roughness: float, glow := 0.0) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = colour
	m.metallic = metallic
	m.roughness = roughness
	if glow > 0.0:
		m.emission_enabled = true
		m.emission = colour
		m.emission_energy_multiplier = glow
	return m

func shape(mesh: Mesh, at: Vector3, m: Material, parent: Node, node := MeshInstance3D.new()) -> void:
	node.mesh = mesh
	node.material_override = m
	node.position = at
	parent.add_child(node)

# A tone made here, so the pack needs no sound files. left and right are 0 to 1.
func tone(hz: float, seconds: float, left: float, right: float, loop := false) -> AudioStreamWAV:
	var count := int(RATE * seconds)
	var data := PackedByteArray()
	data.resize(count * 4)
	for i in count:
		var fade := 1.0 if loop else minf(1.0, minf(i, count - i) / 480.0)
		var v := sin(TAU * hz * i / RATE) * 32000.0 * fade
		data.encode_s16(i * 4, int(v * left))
		data.encode_s16(i * 4 + 2, int(v * right))
	var wav := AudioStreamWAV.new()
	wav.format = AudioStreamWAV.FORMAT_16_BITS
	wav.mix_rate = RATE
	wav.stereo = true
	wav.data = data
	if loop:
		wav.loop_mode = AudioStreamWAV.LOOP_FORWARD
		wav.loop_end = count
	return wav

func play(stream: AudioStreamWAV, what: String) -> void:
	beeps.stream = stream
	beeps.play()
	announced = what
	print("scene: sound: ", what)

func _ready() -> void:
	print("scene: started on ", OS.get_name(), ", audio ", AudioServer.get_driver_name(), " at ",
		int(AudioServer.get_mix_rate()), " Hz, pads ", Input.get_connected_joypads())
	Input.joy_connection_changed.connect(_on_pad)

	var environment := Environment.new()
	environment.background_mode = Environment.BG_SKY
	environment.sky = Sky.new()
	environment.sky.sky_material = ProceduralSkyMaterial.new()
	environment.ssao_enabled = true
	environment.glow_enabled = true
	environment.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	var world := WorldEnvironment.new()
	world.environment = environment
	add_child(world)

	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-45, 35, 0)
	sun.shadow_enabled = true
	add_child(sun)

	add_child(camera)

	var ground := PlaneMesh.new()
	ground.size = Vector2(40, 40)
	shape(ground, Vector3.ZERO, material(Color(0.55, 0.42, 0.28), 0.0, 0.9), self)

	add_child(spinner)
	for i in 8:
		var angle := TAU * i / 8.0
		var at := Vector3(cos(angle) * 4.0, 1.0, sin(angle) * 4.0)
		var mesh: Mesh = [BoxMesh.new(), SphereMesh.new(), TorusMesh.new(), CylinderMesh.new()][i % 4]
		shape(mesh, at, material(Color.from_hsv(i / 8.0, 0.8, 0.9), 0.1 + 0.8 * (i % 2), 0.15 + 0.1 * i), spinner)
	shape(SphereMesh.new(), Vector3(0, 1, 0), material(Color(1.0, 0.7, 0.2), 0.0, 0.5, 4.0), self, player)

	var layer := CanvasLayer.new()
	add_child(layer)
	label.position = Vector2(60, 50)
	label.add_theme_font_size_override("font_size", 32)
	layer.add_child(label)

	add_child(hum)
	add_child(beeps)
	hum.stream = tone(110.0, 1.0, 1.0, 1.0, true)
	hum.volume_db = -20.0
	hum.play()
	left_beep = tone(440.0, 0.8, 0.6, 0.0)
	right_beep = tone(660.0, 0.8, 0.0, 0.6)
	both_beep = tone(880.0, 0.3, 0.5, 0.5)

	await get_tree().create_timer(2.0).timeout
	play(left_beep, "LEFT speaker")
	await get_tree().create_timer(1.5).timeout
	play(right_beep, "RIGHT speaker")

# A method, not a lambda: a lambda on this signal made the computer's engine crash when it closed.
func _on_pad(device: int, connected: bool) -> void:
	print("scene: pad ", device, (" connected: " + Input.get_joy_name(device)) if connected else " disconnected")

func _input(event: InputEvent) -> void:
	if not event is InputEventJoypadButton:
		return
	print("scene: button ", event.button_index, " ", "down" if event.pressed else "up")
	if not event.pressed:
		return
	match event.button_index:
		JOY_BUTTON_A:  # cross
			play(both_beep, "beep with strong rumble")
			Input.start_joy_vibration(event.device, 0.0, 1.0, 0.4)
		JOY_BUTTON_X:  # square
			play(left_beep, "LEFT speaker, light rumble")
			Input.start_joy_vibration(event.device, 1.0, 0.0, 0.4)
		JOY_BUTTON_B:  # circle
			play(right_beep, "RIGHT speaker")
		JOY_BUTTON_Y:  # triangle
			hum.stream_paused = not hum.stream_paused
			announced = "hum off" if hum.stream_paused else "hum on"
		JOY_BUTTON_START:
			finish("OPTIONS pressed")

func _process(delta: float) -> void:
	time += delta
	spinner.rotate_y(delta * 0.7)

	var pads := Input.get_connected_joypads()
	var text := "No controller\n"
	if not pads.is_empty():
		var pad: int = pads[0]
		var left := Vector2(Input.get_joy_axis(pad, JOY_AXIS_LEFT_X), Input.get_joy_axis(pad, JOY_AXIS_LEFT_Y))
		var right := Vector2(Input.get_joy_axis(pad, JOY_AXIS_RIGHT_X), Input.get_joy_axis(pad, JOY_AXIS_RIGHT_Y))
		var l2 := Input.get_joy_axis(pad, JOY_AXIS_TRIGGER_LEFT)
		var r2 := Input.get_joy_axis(pad, JOY_AXIS_TRIGGER_RIGHT)
		peaks["left stick"] = maxf(peaks["left stick"], left.length())
		peaks["right stick"] = maxf(peaks["right stick"], right.length())
		peaks["L2"] = maxf(peaks["L2"], l2)
		peaks["R2"] = maxf(peaks["R2"], r2)

		# Left stick moves the glowing ball as seen on screen; right stick turns and raises the camera.
		var move := Vector2.ZERO if left.length() < 0.15 else left
		var step := Vector3(move.x, 0, move.y).rotated(Vector3.UP, orbit) * delta * 5.0
		player.position = (player.position + step).clamp(Vector3(-12, 1, -12), Vector3(12, 1, 12))
		if absf(right.x) > 0.15:
			orbit -= right.x * delta * 2.0
		if absf(right.y) > 0.15:
			height = clampf(height + right.y * delta * 4.0, 1.5, 12.0)
		hum.pitch_scale = clampf(1.0 + r2 * 2.0 - l2 * 0.5, 0.5, 3.0)

		var down := []
		for button in range(15):
			if Input.is_joy_button_pressed(pad, button):
				down.append(button)
		text = "%s\nleft %.2f %.2f   right %.2f %.2f\nL2 %.2f   R2 %.2f\nbuttons %s\n" % [Input.get_joy_name(pad),
			left.x, left.y, right.x, right.y, l2, r2, down]

	camera.look_at_from_position(Vector3(0, height, 10).rotated(Vector3.UP, orbit), Vector3(0, 0.5, 0))
	label.text = text + "\n%s\n\nCROSS beep + rumble    SQUARE left + light rumble    CIRCLE right\nTRIANGLE hum on/off    R2 / L2 hum pitch    OPTIONS quit\n%d fps, closes in %d s" % [
		announced, Engine.get_frames_per_second(), int(LIMIT - time)]

	if int(time) > second:
		second = int(time)
		if second % 10 == 0:
			print("scene: %d s, %d fps, sound position %.1f s" % [second, Engine.get_frames_per_second(), hum.get_playback_position()])
	if time > LIMIT:
		finish("time limit")

var finished := false

func finish(why: String) -> void:
	if finished:
		return
	finished = true
	print("scene: largest values: ", peaks)
	print("scene: done (", why, ")")
	get_tree().quit()
