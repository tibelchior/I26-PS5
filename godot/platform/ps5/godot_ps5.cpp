// The title's entry: Godot's usual start, with the game pack next to the title. Logs, crash reports and the way out
// are in the C glue (ps5/ps5_main.c), which calls this as main().
#include "os_ps5.h"

#include "main/main.h"

#include <cstdio>
#include <cstdlib>

int main(int argc, char *argv[]) {
	OS_PS5 os;
	Error err = Main::setup(argv[0], argc - 1, &argv[1]);
	if (err != OK) {
		fprintf(stderr, "godot: setup failed (%d)\n", int(err));
		return err == ERR_HELP ? 0 : 1;
	}
	if (Main::start() == EXIT_SUCCESS) {
		os.run();
	} else {
		os.set_exit_code(EXIT_FAILURE);
	}
	Main::cleanup();
	return os.get_exit_code();
}
