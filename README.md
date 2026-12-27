<p align="center">
  <img src="assets/banner.png" alt="OutRun 2006: Coast 2 Coast" width="625">
</p>

# or2-emu 🛞

A Demonware server emulator for **OutRun 2006: Coast 2 Coast**.

The official servers are long gone. The goal of the project is to bring OutRun 2006: Coast 2 Coast back online, with crossplay between
every version of the game: PC, Android, PS4, PS5, Xbox, Vita and Switch. It is made to be used
with [OR2-Mod](https://github.com/Gh4zi/OR2-Mod), but OR2-Mod is **not required**: any copy of the
game that can be pointed at a custom Demonware server can use it.

## What works

| Service | Status |
| --- | --- |
| Accounts | Creating an account and signing in |
| Lobby | The encrypted lobby connection and its tasks |
| STUN / NAT | IP discovery, NAT type tests and NAT traversal keep-alives |
| Matchmaking | Hosting, updating, searching for, joining and closing lobbies |
| Leaderboards | Writing scores and reading rows, pages and ranks |
| Storage | The ghost upload |
| Profiles, friends, mail | The tasks the game sends when signing in |

Races themselves are played directly between the players (peer to peer); the server is not in
the way once a race starts.

Not done yet: the lobby search filter (a search returns every open lobby) and downloading files
from storage.

## Building

Windows, Visual Studio 2022 and Premake 5

```
git clone --recursive https://github.com/skkuull/or2-emu.git
cd or2-emu
generate.bat
```

Then open `build\or2-emu.sln` and build the `release` configuration. The program is
`build\bin\x64\release\or2-emu.exe`.

## Running the server

```
or2-emu.exe [--bind <ip>] [--port <port>] [--secondary-port <port>] [--public-ip <ip>] [--data <folder>] [--verbose]
```

| Option | Default | |
| --- | --- | --- |
| `--bind` | `0.0.0.0` | The address to listen on |
| `--port` | `3074` | TCP (auth and lobby) and UDP (STUN) port the game connects to |
| `--secondary-port` | `3076` | UDP port that answers the NAT "different port" test |
| `--public-ip` | none | The address players reach the server at, given to them for the NAT tests |
| `--data` | `data` | Where accounts, leaderboards and uploaded files are kept |
| `--verbose` | off | Log every request |

To host it for other players, open **TCP 3074**, **UDP 3074** and **UDP 3076** to the server, and
start it with `--public-ip` set to its public address:

```
or2-emu.exe --public-ip 203.0.113.10
```

Everything the server keeps is in the `--data` folder: `accounts.bin`, `stats.bin` and
`storage\`. Back that folder up to keep accounts and leaderboards.

## Pointing the game at the server

The game looks up the Demonware host names (`auth.outrun2.mmp.demonware.net`,
`lsg.outrun2.mmp.demonware.net`, `outrun2.stun.*.demonware.net`); each way below sends all of
them to your server instead.

### OR2-Mod

In `options.ini`, next to `OR2-Mod.exe`, set `online_server` to the server's address or host name:

```ini
online_server=203.0.113.10
```

For a server on the same PC, use `127.0.0.1`.

### The original PC game, with OutRun2006Tweaks

[OutRun2006Tweaks](https://github.com/emoose/OutRun2006Tweaks) can redirect the original game. In
`OutRun2006Tweaks.ini`:

```ini
[Misc]
DemonwareServerOverride = 203.0.113.10
```

### Anything else: DNS

Any other version of the game can be pointed at the server through DNS: resolve the host names
above to the server's address, in the system's hosts file or on your router or DNS server. For
example, in `hosts`:

```
203.0.113.10 auth.outrun2.mmp.demonware.net
203.0.113.10 lsg.outrun2.mmp.demonware.net
203.0.113.10 outrun2.stun.us.demonware.net
203.0.113.10 outrun2.stun.eu.demonware.net
```

### Hosting races

Players who host races need the game's own ports reachable too: forward **UDP 41455–41457** to
the hosting PC or console. OutRun2006Tweaks and OR2-Mod try to open them with UPnP.

## License

or2-emu is released under the [MIT License](LICENSE). You can use, change and share it, as long
as the copyright notice and the license text stay with every copy.

### Disclaimer

This software has been created purely for the purposes of academic research. It is not intended to be used to attack other systems. Project maintainers are not responsible or liable for misuse of the software. Use responsibly. Also, this goes over that this repo does not provide any kind of files shipped from the original game. All code provided here is purely made without the help of any leaked code, or any of that sort. OutRun is a trademark of SEGA. This project is not affiliated with SEGA or Demonware.
