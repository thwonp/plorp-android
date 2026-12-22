# Core test harness

`corerun` runs one core without a frontend and times it. `build.sh` builds it on the build host; put it in `build/harness/`.

    cores/harness/run.sh one35 fceumm 'NES/Game.nes' -t -i auto     # one run
    cores/harness/sweep.sh one35 < list                             # lines: core|Shelf/Game.ext|args

`corerun.c` lists the arguments. Look at the screenshots (`build/shots`) before you quote a number: a run that stopped in a
menu is not gameplay. `-p` paces at real speed after the warm-up; use it for heavy cores.
`AS_APP=1` runs with the debug app's uid, so with its limits on executable and shared memory. It is still not the app:
a core that loads here can fail in the app process (Yabanjin's thread-locals did), so start each new core there once too.

