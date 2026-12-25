# DNS Switcher

Switch IPv4 DNS from the Windows 11 taskbar. One click applies your favorite profile. Click again to restore the adapter’s previous DNS settings, including automatic DNS.

![DNS Switcher with Cloudflare selected and the taskbar switch on](preview/dns-switcher.png)

The **star** marks your favorite. The **check** shows which profile matches the current DNS settings. Here, Cloudflare is both active and starred. Response times are illustrative.

## Install

You need [Windhawk](https://windhawk.net/) on Windows 11 x64.

1. Open [windhawk-dns-switcher.wh.cpp](windhawk-dns-switcher.wh.cpp) and copy the entire file.
2. In Windhawk, create a local mod and replace the sample code with what you copied.
3. Compile and enable the mod. Look for **DNS** on the primary taskbar.

Windows may ask for administrator permission when you switch or restore DNS.

## Choose a server

Right-click **DNS** and select a profile to apply it. Click a star to change your favorite or drag the six dots to reorder the list. Both actions leave your DNS settings unchanged.

| Taskbar switch | What it means |
| --- | --- |
| Gray | Click to apply your favorite. |
| Green | Click to restore the saved settings, even after switching profiles. |
| Amber | Wait for Windows to finish the change. |
| Red | Hover over the switch to check the adapter and last result. |

**Before disabling or uninstalling**, click **Stop** in the menu on each adapter you changed. If you use several adapters, select each one in Settings first.

## Add a profile

Open **DNS Switcher → Details → Settings** in Windhawk. Under **DNS profiles**, add a name and one or two IPv4 addresses. Put the primary address first.

| Name | IPv4 |
| --- | --- |
| Cloudflare | `1.1.1.1, 1.0.0.1` |
| Quad9 | `9.9.9.9` |

Use the menu beside a profile to remove it. Save your changes. You can edit up to 32 profiles without recompiling.

Leave **Adapter** blank to follow the IPv4 route to `1.1.1.1`, or enter an exact adapter name such as `Wi-Fi`. The mod leaves IPv6 alone. Browsers and VPNs may use their own DNS settings.

## Check latency

By default, opening the menu sends one unencrypted DNS query for `example.com` to each distinct primary server over UDP port 53. Each time reflects one reply. **Timeout** means no matching reply arrived within two seconds.

For manual checks, turn off **Check latency on open** and click **Refresh** in the menu. Closing the menu cancels pending checks.

## License

[MIT](LICENSE). The source includes the [Lucide](https://lucide.dev/) icons and their license notices.
