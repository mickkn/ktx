# KTX: a QuakeWorld server modification
![KTX Logo](https://raw.githubusercontent.com/QW-Group/ktx/master/resources/logo/ktx.png)

**[KTX][ktx]** (Kombat Teams eXtreme) is a popular **QuakeWorld** server modification, adding numerous features to the core features of the server.

Although it had been developed to be **Quakeworld** server agnostic, it has over the years been developed very close to **[MVDSV][mvdsv]** to which it has become an extent, thus compatibility with other **Quakeworld** servers might not have been maintained.

## Getting Started

The following instructions will help you get **[KTX][ktx]** installed on a running **[MVDSV][mvdsv]** server using prebuilt binaries. Details on how to compile your own **[KTX][ktx]** binary will also be included to match specific architectures or for development purposes.

## Supported architectures

The following architectures are fully supported by **[KTX][ktx]** and are available as prebuilt binaries:
* Linux amd64 (Intel and AMD 64-bits processors)
* Linux i686 (Intel and AMD 32-bit processors)
* Linux aarch (ARM 64-bit processors)
* Linux armhf (ARM 32-bit processors)
* Windows x64 (Intel and AMD 64-bits processors)
* Windows x86 (Intel and AMD 32-bit processors)

## Prebuilt binaries

You can find the prebuilt binaries on [this download page][ktx-builds].

## Prerequisites

**[KTX][ktx]** is a server mod and won't run without a proper **Quakeworld** server set up. **[MVDSV][mvdsv]** is the recommended one, but **[FTE][fte]** might work as well (unconfirmed with current code).

## Installing

For more detailed information we suggest looking at the [nQuake server][nquake-linux], which uses **[MVDSV][mvdsv]** and **[KTX][ktx]** as **QuakeWorld** server.

## CTF bots

Build with `BOT_SUPPORT` enabled and put the map's waypoint file at
`bots/maps/<mapname>.bot` in the KTX game directory. CTF uses the existing `.bot`
format; routes must cover both flag bases and the paths between them. Use the
waypoint editor (`k_fb_options 2`) and `botcmd save` to create routing for maps
without a waypoint file.

Enable bots with `botcmd enable` (reloads the map), then add bots:

```text
botcmd addbot 10 red defend
botcmd addbot 10 blue attack
```

The arguments are skill, team, and role. Omitting the role defaults to attack;
omitting the team balances bots between red and blue. Defenders guard their flag,
hunt its carrier when stolen, and return it when dropped. Attackers steal the
enemy flag or escort a teammate carrying it. All flag-carrying bots head home to
capture, recovering their own flag first if necessary. Flag interactions require
an active match or practice mode. Grappling-hook navigation is not supported;
waypoint routes must be traversable without it.

## Team Fortress

The `fortress` mode plays like Team Fortress 2.9 on existing Team Fortress maps such as `2fort5`.
The code is KTX's own and comes without maps, models or sounds of Team Fortress.

To offer it, add 4096 to `k_allowed_free_modes` (8191 allows all modes). Players then switch to it with
`fortress`, which reloads the map. `set k_defmode fortress` starts the server with it. For a matchless server
use `set k_mode 5` in `configs/usermodes/matchless/default.cfg`.

If the original Team Fortress files are in the game directory (for example as `pak0.pak`), their models and
sounds are used. Without them stock Quake ones take their place. Files are looked up when a map loads.

| Setting | Default | Meaning |
| --- | --- | --- |
| `k_tf_teamplay` | 21 | Damage to team-mates, a bit mask: 2 halves and 4 cancels bullets and the like, 8 halves and 16 cancels explosions and fire |
| `k_tf_respawn_delay` | 0 | Seconds the dead have to wait; 0 leaves it to the map |
| `k_tf_limit_<class>` | 0 | Most players of a class in a team; 0 for no limit, -1 to forbid it. Classes: `scout`, `sniper`, `soldier`, `demoman`, `medic`, `hwguy`, `pyro`, `spy`, `engineer` |

Everyone picks a team and a class from menus before getting ready. Clients get these aliases to bind:

| For | Aliases |
| --- | --- |
| Everyone | `changeteam`, `changeclass`, a class name such as `medic`, `+gren1`, `+gren2`, `special`, `reload`, `discard`, `dropammo`, `dropitems`, `saveme`, `id`, `inv`, `flaginfo`, `showtf`, `showclasses`, `lastweapon` |
| Scout | `autoscan`, `scan`, `scansound`, `scanf`, `scane` |
| Sniper | `autozoom`, `zoomtoggle` |
| Demoman | `detpipe`, `det5`, `det20`, `det50` |
| Medic | `medikit` |
| Spy | `disguise`, `feign`, `sfeign` |
| Engineer | `build`, `detsentry`, `detdispenser` |

`special` does what suits the class. Zooming changes `fov`; use `setinfo tf_fov <fov>` if yours isn't 90.

Bots join as soldiers but know nothing of classes, buildings or goals.

## Contributing

After cloning the repository, install the pre-commit hook to ensure consistent line endings and trailing newlines:

```bash
pre-commit install
```

The CTF bot goal tests can be built with `cmake -B build -DBOT_TESTS=ON`,
then `cmake --build build --target bot_ctf_test` and
`ctest --test-dir build -R bot_ctf_goals --output-on-failure`.

The Team Fortress damage tests are built with `-DTF_TESTS=ON`; their target is `tf_combat_test` and
their test `tf_combat`.

## Building binaries

### Build from source with CMake

Assuming you have installed essential build tools and ``CMake``
```bash
mkdir build && cmake -B build . && cmake --build build
```
Build artifacts would be inside ``build/`` directory, for unix like systems it would be ``qwprogs.so``.

You can also use ``build_cmake.sh`` script, it mostly suitable for cross compilation
and probably useless for experienced CMake user.
Some examples:
```
./build_cmake.sh linux-amd64
```
should build KTX for ``linux-amd64`` platform, release version, check [cross-cmake](tools/cross-cmake) directory for all platforms

```
B=Debug ./build_cmake.sh linux-amd64
```
should build KTX for linux-amd64 platform with debug

```
V=1 B=Debug ./build_cmake.sh linux-amd64
```
should build KTX for linux-amd64 platform with debug, verbose (useful if you need validate compiler flags)

```
V=1 B=Debug BOT_SUPPORT=OFF ./build_cmake.sh linux-amd64
```

same as above but compile without bot support

```
G="Unix Makefiles" ./build_cmake.sh linux-amd64
```

force CMake generator to be unix makefiles

```
./build_cmake.sh linux-amd64 qvm
```

build KTX for ``linux-amd64`` and ``QVM`` version, you can provide
any platform combinations.

The ``QVM`` build needs ``q3lcc``, ``q3rcc`` and ``q3cpp`` from
[q3lcc][q3lcc] on your ``PATH``:

```
git clone https://github.com/ec-/q3lcc.git
make -C q3lcc PLATFORM=$(uname -s) ARCH=$(uname -m)
cp q3lcc/build-*/q3lcc q3lcc/build-*/q3rcc q3lcc/build-*/q3cpp ~/.local/bin/
```

On macOS add ``CC="cc -D_FORTIFY_SOURCE=0"`` to the ``make`` command,
as the SDK's ``memmove`` macro breaks the build of ``q3cpp``.

Alternatively, the [ktx-qvm][ktx-qvm] container image has the toolchain
already installed. Run it from the KTX checkout and it writes the ``QVM``
to ``build/qvm/qwprogs.qvm``:

```
docker run --rm --user "$(id -u):$(id -g)" -v "$PWD":/src ghcr.io/qw-group/ktx-qvm
```

## Versioning

For the versions available, see the [tags on this repository][ktx-tags].

## Authors

(Listed by last name alphabetic order)

* **Ivan** *"qqshka"* **Bolsunov**
* **Dominic** *"oldman"* **Evans**
* **Foobar**
* **Anton** *"tonik"* **Gavrilov**
* **Andrew** *"ult"* **Grondalski**
* **Paul Klumpp**
* **Niclas** *"empezar"* **Lindström**
* **Dmitry** *"disconnect"* **Musatov**
* **Peter** *"meag"* **Nicol**
* **Andreas** *"molgrum"* **Nilsson**
* **Alexandre** *"deurk"* **Nizoux**
* **Tero** *"Renzo"* **Parkkonen**
* **Joseph** *"bogojoker"* **Pecoraro**
* **Michał** *"\_KaszpiR\_"* **Sochoń**
* **Jonny** *"dimman"* **Svärd**
* **Vladimir** *"VVD"* **Vladimirovich**
* **Florian** *"Tuna"* **Zwoch**

## Code of Conduct

We try to stick to our code of conduct when it comes to interaction around this project. See the [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md) file for details.

## License

This project is licensed under the GPL-2.0 License - see the [LICENSE.md](LICENSE.md) file for details.

## Acknowledgments

* Thanks to kemiKal, Cenobite, Sturm and Fang for Kombat teams 2.21 which has served as a base for **[KTX][ktx]**.
* Thanks to **Jon "bps" Cednert** for the **[KTX][ktx]** logo.
* Thanks to the fine folks on [Quakeworld Discord][discord-qw] for their support and ideas.

[ktx]: https://github.com/QW-Group/ktx
[ktx-tags]: https://github.com/QW-Group/ktx/tags
[ktx-builds]: https://builds.quakeworld.nu/ktx
[mvdsv]: https://github.com/QW-Group/mvdsv
[q3lcc]: https://github.com/ec-/q3lcc
[ktx-qvm]: https://github.com/QW-Group/ktx-qvm
[nquake-linux]: https://github.com/nQuake/server-linux
[discord-qw]: http://discord.quake.world/
