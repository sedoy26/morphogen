# Contributing

**Something wrong?** [Open an issue](https://github.com/sedoy26/morphogen/issues/new/choose). The scene, what you pressed and the version are what help most. In the browser version, the Copy session button records exactly what you did.

If the FM-1 restarted by itself, `python3 base/tools/fm1_remote.py crashes` prints its crash record. Paste that in.

**Sending a change?**

1. `tests/run.sh` has to pass. It covers the engine, the simulator, the FM-1 build and the browser version.
2. If you change the sound or the load, say how it behaves on a real FM-1: SEL + GLO shows the processor's load and the voices it dropped.
3. A save from an older version has to keep loading. If you change what is stored, raise the version in `app/app.c` and add a test like `tests/host/v6load.txt`.
4. If you change a page or a control, update `app/docs/MANUAL.md` and the help in `app/web/emu/index.html`. A test checks that the help names every one.

By contributing you agree that your work is under MPL-2.0.
