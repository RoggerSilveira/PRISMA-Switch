# PRISMA! for Nintendo Switch

[Português](README.pt-BR.md)

**This is the app that runs on the Switch.** It shows your PC games in a console-style menu and plays them over the network. It needs the [PRISMA! PC app](https://github.com/RoggerSilveira/prisma).

> **Not tested on a console yet, and there is no ready-made download.**

![Home](https://raw.githubusercontent.com/RoggerSilveira/prisma/main/docs/img/app-home.jpg)
![Library](https://raw.githubusercontent.com/RoggerSilveira/prisma/main/docs/img/app-library.jpg)

## The two projects
| Project | Runs on | What it does |
|---|---|---|
| [prisma](https://github.com/RoggerSilveira/prisma) | PC | Finds the games, protects the PC, guest mode. **Start there.** |
| PRISMA-Switch (this one) | Switch | Shows the games and plays them |

## Where this comes from
It is a changed copy (a *fork*) of [Moonlight-Switch](https://github.com/XITRIX/Moonlight-Switch) by XITRIX and others, which does the streaming. That is why most files and the commit history here are theirs.

**PRISMA! added:** the menu, the "at home / away from home" screen, refusing a PC that is not yours, checks on everything received from the PC, sounds, pause menu and icon. The interface is in Portuguese for now.

## Build
Clone with `--recursive`. The Moonlight-Switch [build notes](https://github.com/XITRIX/Moonlight-Switch#build-moonlight-switch) apply.

**Switch** (devkitPro with its libraries):
```bash
cmake -B build/switch -DCMAKE_BUILD_TYPE=Release -DPLATFORM_SWITCH=ON -DUSE_DEKO3D=ON -DCMAKE_DEPENDS_USE_COMPILER=FALSE
make -C build/switch Moonlight.nro -j8
```
Without the last option the build failed on Windows with "multiple target patterns". If configuring fails the first time, run it again.

**Windows test build** (MSYS2 UCRT64):
```bash
cmake -B build/windows -DCMAKE_BUILD_TYPE=Release -DPLATFORM_DESKTOP=ON -DUSE_D3D11=ON
cmake --build build/windows -j6
```

**Test build:** add `-DPRISMA_TESTE=ON` to the `cmake` line. It enables the `PRISMA_*` environment variables used to test the screens automatically. Regular builds do not contain them.

## License
[GPL-3.0](LICENSE), like the original. PRISMA! changes were written with the help of AI (Claude). Not affiliated with Nintendo, Moonlight or XITRIX. Game art in the pictures belongs to its publishers.
