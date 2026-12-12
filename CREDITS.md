# Credits and community engines

Trinity Launcher is a frontend for running Minecraft: Bedrock Edition on Linux.
It does not implement the game engines or the Windows compatibility layer itself;
it downloads, configures, isolates and launches the community projects below.

## Game engines

### mcpelauncher

- Project: [minecraft-linux/mcpelauncher-manifest](https://github.com/minecraft-linux/mcpelauncher-manifest)
- Client: [`mcpelauncher-client`](https://github.com/minecraft-linux/mcpelauncher-client)
- Role in Trinity: runs Android builds of Minecraft Bedrock on Linux and macOS.
  Trinity uses `mcpelauncher-client` to launch extracted APKs and
  `mcpelauncher-extract` to prepare their data.

### Cinnabar

- Project: [cinnabar-mc/cinnabar](https://github.com/cinnabar-mc/cinnabar)
- Role in Trinity: community open-source Minecraft Bedrock client written in
  Rust, with `wgpu` rendering, a Go networking core and support for sandboxed
  WebAssembly (`.wasm`) client mods.

### BedrockOnLinux

- Project: [Wyze3306/BedrockOnLinux](https://github.com/Wyze3306/BedrockOnLinux)
- Role in Trinity: downloads and runs the official Minecraft Bedrock GDK build
  for Windows on Linux through Wine/Proton, including the Xbox sign-in, game
  download and Wine prefix management.

## Core technologies

- [Qt 6](https://www.qt.io/) provides the launcher interface, networking and
  process management.
- [mcpelauncher-manifest](https://github.com/minecraft-linux/mcpelauncher-manifest)
  and its subprojects are distributed under their own upstream licenses.
- Cinnabar and BedrockOnLinux are independent community projects with their own
  licenses and release policies.

## Disclaimer

Trinity Launcher is not affiliated with Mojang Studios, Microsoft, the
mcpelauncher maintainers, the Cinnabar maintainers or the BedrockOnLinux
maintainer. Minecraft is a trademark of Microsoft Corporation. All trademarks
and project names belong to their respective owners.
