# Inkay (LeafVerse)

This version of Inkay connects your Wii U's **Miiverse** app to **LeafVerse** (https://leafverse.streetisreal.com) instead of Pretendo's Juxtaposition. Every other Pretendo Network service (games, eShop, friends, SpotPass, Wara Wara Plaza data and so on) stays on Pretendo.

## Installing
1. You need Aroma and a Pretendo Network ID (PNID) signed in on the console.
2. Download `Inkay-pretendo.wms` and `Inkay-pretendo.wps` from this repository's latest build (GitHub **Actions**, artifact `inkay`).
3. Copy `Inkay-pretendo.wms` to `sd:/wiiu/environments/aroma/modules/` and `Inkay-pretendo.wps` to `sd:/wiiu/environments/aroma/plugins/`, replacing Pretendo's files.
4. Turn on the Wii U. A notification saying **Using Pretendo Network (LeafVerse)** means it worked.

To go back to Juxtaposition, put Pretendo's normal Inkay files back.

## How LeafVerse sign-in works
When Miiverse asks for a sign-in token, this plugin sends LeafVerse's own token instead of Pretendo's. It contains only your PNID number, a random key and your country. The key is kept per account in `sd:/wiiu/leaf/acc_<pid>_key.txt`, so keep that folder. Keys made by older LeafVerse plugins keep working. No birthday, gender or console serial number is sent. Every other app still gets its normal Pretendo token.

## Credits and licence
This is a modified version of [Inkay](https://github.com/PretendoNetwork/Inkay) by Pretendo Network and its contributors (based on commit f3a18d7).

**Modified by Streetisreal (LeafVerse), December 2026.** The changes are:
- Miiverse discovery points to LeafVerse;
- the Miiverse applet allowlist covers `.streetisreal.com`;
- the Juxtaposition purple recolour is removed, so Miiverse stays green;
- a new LeafVerse sign-in module (`src/patches/leaf_token.cpp`);
- LeafVerse naming.

This project is free software under the GNU General Public License v3 (see `LICENSE`).

---

# Inkay - Aroma patches for Pretendo

[![Pretendo network logo](https://github.com/PretendoNetwork/website/raw/master/public/assets/images/opengraph/opengraph-image.png)](https://pretendo.network)

Inkay is an Aroma/WUPS plugin that patches various Nintendo Network URLs on a Wii U to use Pretendo Network instead. It also (for the time being) bypasses SSL verification in most cases. It redirects Nintendo Network in:

- IOSU-side connections (Friends, SpotPass, accounts etc.)
- Account Settings
- NNCS
- Nintendo eShop
- Miiverse (in-game)
- Miiverse applet

Inkay also includes game-specific patches to add extra features:
- Modpack-specific matchmaking for global, regional rooms (by simulating extra DLC) - **Mario Kart 8**
- P2P port override for better connection stability (if you port forward) - **Minecraft: Wii U Edition**, **Mario Kart 8**, **Splatoon**

## Requirements
Inkay is only supported on the release version of Aroma configured for autoboot/coldboot. Other configurations (specifically lacking coldboot) may cause issues with SpotPass.

## Safety
Inkay's patches are all temporary, and only applied in-memory without modifying your console. The SSL patch, while also temporary, could reduce the overall security of your console while active - this is because it no longer checks if a server is verified. However, this does not apply to the Internet Browser, where SSL still works as expected.

## Compiling - Docker
Inkay's dependencies and build tooling can be handled as a container, which is recommended for WUPS plugins. Using `docker` or `podman`:
```shell
docker build -t inkay .
docker run --rm -v $(pwd):/app inkay make
# you can replace "make" with other commands - e.g. make clean
```
If using `podman` on SELinux systems (like Fedora Linux), you might need to use `$(pwd):/app:Z` instead of `$(pwd):/app`.

## Compiling - System
Inkay has the following dependencies aside from devkitPPC and wut:
- [WiiUPluginSystem](https://github.com/wiiu-env/WiiUPluginSystem)
- [WiiUModuleSystem](https://github.com/wiiu-env/WiiUModuleSystem)
- [libmocha](https://github.com/wiiu-env/libmocha)
- [libkernel](https://github.com/wiiu-env/libkernel/)
- [libnotifications](https://github.com/wiiu-env/libnotifications/)
- [libfunctionpatcher](https://github.com/wiiu-env/libfunctionpatcher)

Each of these should be `make install`-able. After that, you can compile Inkay with `make`.

## TODO
See [Issues](https://github.com/PretendoNetwork/Inkay/issues).
