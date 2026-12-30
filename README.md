<img src="assets/sce_sys/icon0.png" width="128" alt="ZeroVita icon">

# ZeroVita

Connect your PS Vita to ZeroTier for remote development with VitaAgentBridge.

## Setup

Requires a modded Vita with **Enable Unsafe Homebrew** enabled. Firmware: 3.60, 3.65, 3.67 or 3.68.

1. Install [ZeroVita.vpk](https://github.com/CosmicEventHorizon/ZeroVita/releases/latest/download/ZeroVita.vpk) with VitaShell.
2. Open ZeroVita, enter your ZeroTier network ID, and connect.
3. Authorize your Vita in [ZeroTier Central](https://my.zerotier.com/).

Once connected, return to LiveArea. ZeroVita keeps running in the background. Open it once after each reboot.

## Remote development

Install [VitaAgentBridge](https://github.com/hotdog-face/vita-agent-bridge) and connect your computer to the same ZeroTier network. Use the address shown in ZeroVita to upload builds, launch apps, take screenshots, and retrieve logs through the bridge.

## Notes

- Some apps may interrupt the connection for about 25 seconds while it reconnects.
- Sleep pauses the connection.

## Credits

[libzt](https://github.com/zerotier/libzt), [ZeroTier One](https://github.com/zerotier/ZeroTierOne), [BGFTP](https://github.com/GrapheneCt/BGFTP), [SharedFb-PSV](https://github.com/GrapheneCt/SharedFb-PSV), [Tailvita MCP](https://github.com/liambsulliva/tailvita-mcp), [LowMemMode](https://github.com/GrapheneCt/LowMemMode), and [font8x8](https://github.com/dhepper/font8x8).

[Building](BUILDING.md) · [License](LICENSE) · [Third-party licenses](licenses/)
