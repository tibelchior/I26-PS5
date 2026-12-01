# answers for the checks that would run a program (the build computer cannot run PS5 code)
set(HAVE_SCHED_GETCPU 0 CACHE STRING "" FORCE)
set(HAVE_CLOCK_MONOTONIC 1 CACHE STRING "" FORCE)
set(HAVE_CLOCK_MONOTONIC_COARSE 0 CACHE STRING "" FORCE)
# exported by no module a title loads
set(HAVE_SCHED_GETAFFINITY 0 CACHE STRING "" FORCE)
set(HAVE_SCHED_SETAFFINITY 0 CACHE STRING "" FORCE)
set(HAVE_CLOCK_NANOSLEEP 0 CACHE STRING "" FORCE)
set(HAVE_SHM_OPEN_THAT_WORKS_WELL_ENOUGH_WITH_MMAP_EXITCODE 1 CACHE STRING "" FORCE)
set(HAVE_CLOCK_REALTIME_EXITCODE 0 CACHE STRING "" FORCE)
# Folders are read through libps5platform's opendir/readdir (a title's own is refused). It has no readdir_r, and the
# console's would be handed the platform's DIR; its entries leave d_namlen unset.
set(HAVE_READDIR_R 0 CACHE INTERNAL "" FORCE)
set(HAVE_DIRENT_NAME_LEN 0 CACHE INTERNAL "" FORCE)
