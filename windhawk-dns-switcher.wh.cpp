// ==WindhawkMod==
// @id              windhawk-dns-switcher
// @name            DNS Switcher
// @description     Switch IPv4 DNS and restore the adapter's previous settings from the Windows 11 taskbar.
// @version         1.0.0
// @author          nsettasak
// @include         explorer.exe
// @architecture    x86-64
// @license         MIT
// @compilerOptions -DWIN32_LEAN_AND_MEAN -luser32 -lgdi32 -lgdiplus -ldwmapi -lole32 -loleaut32 -lruntimeobject -lwindowsapp -lshell32 -lcomctl32 -lws2_32 -liphlpapi -ladvapi32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# DNS Switcher

![DNS Switcher with Cloudflare selected and the taskbar switch on](https://raw.githubusercontent.com/nsettasak/windhawk-dns-switcher/main/preview/dns-switcher.png)

Click **DNS** on the Windows 11 taskbar to apply your favorite IPv4 profile.
Click again to restore the adapter’s previous settings, including automatic DNS.

**Right-click DNS** to choose a different profile. The check marks the current
profile. Click a star to change your favorite or drag the six dots to reorder.
Neither action changes your connection.

## Add a profile

Open **Settings → DNS profiles**. Enter a name such as `Quad9` and put
`9.9.9.9, 149.112.112.112` in **IPv4**. The second address is optional.

## Check response times

Opening the menu sends an unencrypted DNS query for `example.com` to each
distinct primary server. Turn off **Check latency on open** to run checks
only when you click **Refresh**.

**Before disabling or removing the mod**, use **Stop** on each adapter you
changed. Windows may ask for administrator permission. IPv6, browser secure
DNS and VPN policies are outside the mod’s scope.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- dnsProfiles:
  - - name: Cloudflare
      $name: Name
    - addresses: "1.1.1.1, 1.0.0.1"
      $name: IPv4
  - - name: Google
    - addresses: "8.8.8.8, 8.8.4.4"
  $name: DNS profiles
  $description: Enter the primary IPv4 address first. Add a comma and a second address if needed.
- motion: onAlways
  $name: Animation
  $options:
  - onAlways: Always on
  - system: Follow Windows
  - disabled: "Off"
- autoLatency: true
  $name: Check latency on open
  $description: Queries example.com over UDP. Turn off for manual refresh.
- position: tray_left
  $name: Taskbar position
  $options:
  - tray_left: Left of tray
  - tray_hidden_icons_right: After hidden icons
  - tray_before_omni_left: Before network
  - tray_before_clock: Before clock
  - tray_right: Right of tray
- menuTheme: normal
  $name: Menu theme
  $options:
  - normal: Normal
  - transparent: Transparent
  - frosted: Frosted glass
  - acrylic: Acrylic
  - mica: Mica
  - micaAlt: Mica Alt
- appearance: system
  $name: Color mode
  $options:
  - system: Follow Windows
  - light: Light
  - dark: Dark
- menuOpacity: 55
  $name: Glass opacity (25–100%)
- fontSize: 12
  $name: Text size (9–18)
- spacing: 3
  $name: Side spacing (0–24 px)
- adapter: ""
  $name: Adapter (blank for auto)
- flush: true
  $name: Clear DNS cache after switching
*/
// ==/WindhawkModSettings==

/*
MIT License

Copyright (c) 2026 nsettasak
Taskbar integration adapted from Taskbar AI Usage (c) 2026 Sof2245
and Taskbar AI Quota Bars (c) Cleroth

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <algorithm>
#include <string>
#include <vector>
#include <optional>
using std::wstring;
using std::vector;

struct Profile { wstring name, ips; };

static std::optional<wstring> normalize(const wstring& value) {
    wstring out;
    size_t pos = 0;
    while ((pos = value.find_first_not_of(L" ,\t", pos)) != wstring::npos) {
        auto end = value.find_first_of(L" ,\t", pos);
        auto token = value.substr(pos, end - pos);
        IN_ADDR ip{};
        if (InetPtonW(AF_INET, token.c_str(), &ip) != 1 || !ip.S_un.S_addr ||
            ip.S_un.S_un_b.s_b1 >= 224) return {};
        if (!out.empty()) out += L",";
        out += token;
        pos = end;
    }
    return out;
}

static wstring trimField(const wstring& field) {
    auto first=field.find_first_not_of(L" \t");
    if (first==wstring::npos) return {};
    return field.substr(first,field.find_last_not_of(L" \t")-first+1);
}

static bool addProfile(vector<Profile>& items,wstring name,wstring primary,wstring secondary) {
    name=trimField(name);
    primary=trimField(primary);
    secondary=trimField(secondary);
    if (name.empty() || primary.empty() || primary==secondary ||
        primary.find_first_of(L", \t")!=wstring::npos ||
        secondary.find_first_of(L", \t")!=wstring::npos) return false;
    auto ips=secondary.empty() ? primary : primary+L","+secondary;
    if (normalize(ips)!=ips) return false;
    for (const auto& p:items) if (p.ips==ips) return true;
    items.push_back({name.substr(0,32),ips});
    return true;
}

static bool addProfileRow(vector<Profile>& items,const wstring& row) {
    auto a=row.find(L',');
    if (a==wstring::npos) return false;
    auto b=row.find(L',',a+1);
    return addProfile(items,row.substr(0,a),row.substr(a+1,b-a-1),
                      b==wstring::npos ? L"" : row.substr(b+1));
}

static bool addNamedProfile(vector<Profile>& items,const wstring& name,const wstring& addresses) {
    const auto comma=addresses.find(L',');
    return addProfile(items,name,addresses.substr(0,comma),
                      comma==wstring::npos ? L"" : addresses.substr(comma+1));
}

static void prioritize(vector<Profile>& items, const wstring& order) {
    auto next = items.begin();
    for (size_t pos = 0; pos < order.size();) {
        auto end = order.find(L'|', pos);
        auto ips = order.substr(pos, end - pos);
        auto it = std::find_if(next, items.end(), [&](auto& p){ return p.ips == ips; });
        if (it != items.end()) {
            std::rotate(next, it, it + 1);
            ++next;
        }
        if (end == wstring::npos) break;
        pos = end + 1;
    }
}

// A pending switch can survive Explorer restarting while UAC is open.
static bool managed(const wstring& current, const wstring& applied, const wstring& pending) {
    // An empty record field means no change is tracked. DHCP has its own marker.
    const wstring key = current.empty() ? L"auto" : current;
    return key == applied || key == pending;
}


#include <chrono>
#include <cmath>
#include <objidl.h>
#include <gdiplus.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <windowsx.h>

static wstring tracked(const wstring& value) {
    return value.empty() ? L"auto" : value;
}
// A cancelled request must not claim a later, unrelated DNS change.
static wstring confirmedRecord(bool active,const wstring& original,const wstring& current) {
    return active ? original+L"|" + tracked(current)+L"|" : wstring{};
}

static size_t profileIndex(const vector<Profile>& items,const wstring& ips) {
    auto found=std::find_if(items.begin(),items.end(),[&](const auto& p){return p.ips==ips;});
    return found-items.begin();
}
namespace switchMotion {
constexpr UINT slideMs=370, amberMs=210;
enum class Phase { idle, slide, amber };
struct State {
    Phase phase=Phase::idle;
    bool from=false, target=false;
    void begin(bool active,bool restore,bool animated) {
        from=active;
        target=!restore;
        phase=!animated ? Phase::idle : from!=target ? Phase::slide : Phase::amber;
    }
    UINT delay() const {
        return phase==Phase::slide ? slideMs : phase==Phase::amber ? amberMs : 0;
    }
    void advance() { phase=phase==Phase::slide ? Phase::amber : Phase::idle; }
};
}

static bool motionAllowed() {
    BOOL enabled=FALSE;
    return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&enabled,0) && enabled;
}

namespace dnsMenu {
constexpr int restore = 1, moreSettings = 2, play = 3, refreshLatency = 4, select = 100, star = 200, grip = 300;
static wstring movedOrder(const vector<Profile>& items,int from,int to) {
    if (from < 0 || to < 0 || from >= (int)items.size() || to >= (int)items.size()) return {};
    auto copy = items;
    auto moved = copy[from];
    copy.erase(copy.begin()+from);
    copy.insert(copy.begin()+to,moved);
    wstring order;
    for (auto& item : copy) order += item.ips + L"|";
    return order;
}

enum class Theme { Normal, Transparent, Frosted, Acrylic, Mica, MicaAlt };

static Theme parseTheme(const wstring& value) {
    if (value==L"transparent") return Theme::Transparent;
    if (value==L"frosted") return Theme::Frosted;
    if (value==L"acrylic") return Theme::Acrylic;
    if (value==L"micaAlt") return Theme::MicaAlt;
    if (value==L"mica") return Theme::Mica;
    return Theme::Normal;
}

// Lucide SVG paths converted to 24-unit GDI+ geometry. No network or font dependency.
// https://github.com/lucide-icons/lucide/tree/main/icons
/*
ISC License

Copyright (c) 2026 Lucide Icons and Contributors

Permission to use, copy, modify, and/or distribute this software for any
purpose with or without fee is hereby granted, provided that the above
copyright notice and this permission notice appear in all copies.

THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.

---

The following Lucide icons are derived from the Feather project:

airplay, alert-circle, alert-octagon, alert-triangle, aperture, arrow-down-circle, arrow-down-left, arrow-down-right, arrow-down, arrow-left-circle, arrow-left, arrow-right-circle, arrow-right, arrow-up-circle, arrow-up-left, arrow-up-right, arrow-up, at-sign, calendar, cast, check, chevron-down, chevron-left, chevron-right, chevron-up, chevrons-down, chevrons-left, chevrons-right, chevrons-up, circle, clipboard, clock, code, columns, command, compass, corner-down-left, corner-down-right, corner-left-down, corner-left-up, corner-right-down, corner-right-up, corner-up-left, corner-up-right, crosshair, database, divide-circle, divide-square, dollar-sign, download, external-link, feather, frown, hash, headphones, help-circle, info, italic, key, layout, life-buoy, link-2, link, loader, lock, log-in, log-out, maximize, meh, minimize, minimize-2, minus-circle, minus-square, minus, monitor, moon, more-horizontal, more-vertical, move, music, navigation-2, navigation, octagon, pause-circle, percent, plus-circle, plus-square, plus, power, radio, rss, search, server, share, shopping-bag, sidebar, smartphone, smile, square, table-2, tablet, target, terminal, trash-2, trash, triangle, tv, type, upload, x-circle, x-octagon, x-square, x, zoom-in, zoom-out

The MIT License (MIT) (for the icons listed above)

Copyright (c) 2013-present Cole Bemis

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

*/
enum class Icon { Globe, Start, Stop, Reload, Gear, Star, Grip, Checked, Circle, Wifi, Network };
static void drawIcon(HDC dc,Icon icon,int x,int y,int size,COLORREF color,bool fill=false) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    g.TranslateTransform(float(x),float(y));
    g.ScaleTransform(size/24.f,size/24.f);
    Gdiplus::GraphicsPath path;
    switch (icon) {
    case Icon::Globe: // globe
        path.AddEllipse(2.0f,2.0f,20.0f,20.0f);
        path.StartFigure();
        path.AddArc(8.0f,-2.5000f,29.0f,29.0f,-136.3972f,-87.2056f);
        path.AddArc(-13.0f,-2.5000f,29.0f,29.0f,43.6028f,-87.2056f);
        path.StartFigure();
        path.AddLine(2.0f,12.0f,22.0f,12.0f);
        break;
    case Icon::Start: // play
        path.StartFigure();
        path.AddArc(5.0000f,2.9994f,4.0f,4.0f,179.9830f,120.2820f);
        path.AddLine(8.0080f,3.2720f,20.0050f,10.2700f);
        path.AddArc(17.0012f,9.9999f,4.0f,4.0f,-59.8754f,119.6514f);
        path.AddLine(20.0080f,13.7280f,8.0080f,20.7280f);
        path.AddArc(5.0000f,17.0006f,4.0f,4.0f,59.7350f,120.2820f);
        path.CloseFigure();
        break;
    case Icon::Stop: // square
        path.AddArc(3.0f,3.0f,4.0f,4.0f,180.0f,90.0f);
        path.AddArc(17.0f,3.0f,4.0f,4.0f,270.0f,90.0f);
        path.AddArc(17.0f,17.0f,4.0f,4.0f,0.0f,90.0f);
        path.AddArc(3.0f,17.0f,4.0f,4.0f,90.0f,90.0f);
        path.CloseFigure();
        break;
    case Icon::Reload: // refresh-cw
        path.StartFigure();
        path.AddArc(3.0f,3.0f,18.0f,18.0f,180.0f,90.0f);
        path.AddArc(2.2133f,2.9999f,19.5000f,19.5000f,-89.7845f,43.8152f);
        path.AddLine(18.7400f,5.7400f,21.0f,8.0f);
        path.StartFigure();
        path.AddLine(21.0f,3.0f,21.0f,8.0f);
        path.AddLine(21.0f,8.0f,16.0f,8.0f);
        path.StartFigure();
        path.AddArc(3.0f,3.0f,18.0f,18.0f,0.0f,90.0f);
        path.AddArc(2.2867f,1.5001f,19.5000f,19.5000f,90.2155f,43.8152f);
        path.AddLine(5.2600f,18.2600f,3.0f,16.0f);
        path.StartFigure();
        path.AddLine(8.0f,16.0f,3.0f,16.0f);
        path.AddLine(3.0f,16.0f,3.0f,21.0f);
        break;
    case Icon::Gear: // settings
        path.StartFigure();
        path.AddArc(9.6605f,2.0174f,4.6800f,4.6800f,-174.5702f,169.1403f);
        path.AddArc(14.3209f,1.5899f,4.6800f,4.6800f,174.9459f,-109.9235f);
        path.AddArc(16.2764f,5.8417f,4.6800f,4.6800f,-114.4185f,168.8041f);
        path.AddArc(18.9830f,9.6595f,4.6800f,4.6800f,-125.0561f,-109.8877f);
        path.AddArc(16.2764f,13.4773f,4.6800f,4.6800f,-54.3856f,168.8041f);
        path.AddArc(14.3209f,17.7291f,4.6800f,4.6800f,-65.0224f,-109.9235f);
        path.AddArc(9.6605f,17.3016f,4.6800f,4.6800f,5.4298f,169.1403f);
        path.AddArc(5.0001f,17.7287f,4.6800f,4.6800f,-5.0431f,-109.9604f);
        path.AddArc(3.0436f,13.4773f,4.6800f,4.6800f,65.5815f,168.8041f);
        path.AddArc(0.3370f,9.6595f,4.6800f,4.6800f,54.9439f,-109.8877f);
        path.AddArc(3.0454f,5.8429f,4.6800f,4.6800f,125.6662f,168.6793f);
        path.AddArc(4.9981f,1.5899f,4.6800f,4.6800f,114.9776f,-109.9235f);
        path.AddEllipse(9.0f,9.0f,6.0f,6.0f);
        break;
    case Icon::Star: // star
        path.StartFigure();
        path.AddArc(11.4700f,2.0001f,1.0600f,1.0600f,-153.6664f,127.3328f);
        path.AddLine(12.4750f,2.2950f,14.7850f,6.9740f);
        path.AddArc(14.5663f,3.9162f,4.2400f,4.2400f,153.7470f,-55.4392f);
        path.AddLine(16.3800f,8.1340f,21.5460f,8.8900f);
        path.AddArc(20.9400f,8.8845f,1.0600f,1.0600f,-81.7560f,127.4807f);
        path.AddLine(21.8400f,9.7940f,18.1040f,13.4320f);
        path.AddArc(17.4625f,12.8314f,4.2400f,4.2400f,-134.2174f,-55.5210f);
        path.AddLine(17.4930f,15.3100f,18.3750f,20.4500f);
        path.AddArc(17.3231f,20.0122f,1.0600f,1.0600f,-10.0155f,128.0469f);
        path.AddLine(17.6040f,21.0100f,12.9860f,18.5820f);
        path.AddArc(9.8795f,18.3385f,4.2400f,4.2400f,-62.2684f,-55.4632f);
        path.AddLine(11.0130f,18.5820f,6.3960f,21.0100f);
        path.AddArc(5.6180f,20.0116f,1.0600f,1.0600f,62.1036f,127.8476f);
        path.AddLine(5.6260f,20.4500f,6.5070f,15.3110f);
        path.AddArc(2.2977f,12.8315f,4.2400f,4.2400f,9.7619f,-55.5501f);
        path.AddLine(5.8960f,13.4320f,2.1600f,9.7950f);
        path.AddArc(1.9982f,8.8838f,1.0600f,1.0600f,134.0047f,127.9474f);
        path.AddLine(2.4540f,8.8890f,7.6190f,8.1340f);
        path.AddArc(5.1948f,3.9159f,4.2400f,4.2400f,81.7511f,-55.4886f);
        path.CloseFigure();
        break;
    case Icon::Grip: // grip-vertical
        path.AddEllipse(8.0f,11.0f,2.0f,2.0f);
        path.AddEllipse(8.0f,4.0f,2.0f,2.0f);
        path.AddEllipse(8.0f,18.0f,2.0f,2.0f);
        path.AddEllipse(14.0f,11.0f,2.0f,2.0f);
        path.AddEllipse(14.0f,4.0f,2.0f,2.0f);
        path.AddEllipse(14.0f,18.0f,2.0f,2.0f);
        break;
    case Icon::Checked: // circle-check
        path.AddEllipse(2.0f,2.0f,20.0f,20.0f);
        path.StartFigure();
        path.AddLine(16.0f,9.0f,10.5000f,14.5000f);
        path.AddLine(10.5000f,14.5000f,8.0f,12.0f);
        break;
    case Icon::Circle: // circle
        path.AddEllipse(2.0f,2.0f,20.0f,20.0f);
        break;
    case Icon::Wifi: // wifi
        path.StartFigure();
        path.AddLine(12.0f,20.0f,12.0100f,20.0f);
        path.StartFigure();
        path.AddArc(-3.0f,5.0003f,30.0f,30.0f,-131.8103f,83.6206f);
        path.StartFigure();
        path.AddArc(2.0f,10.0004f,20.0f,20.0f,-134.4270f,88.8540f);
        path.StartFigure();
        path.AddArc(7.0f,14.9997f,10.0f,10.0f,-134.4270f,88.8540f);
        break;
    case Icon::Network: // ethernet-port
        path.StartFigure();
        path.AddLine(10.0f,8.0f,10.0f,9.0f);
        path.StartFigure();
        path.AddLine(14.0f,8.0f,14.0f,9.0f);
        path.StartFigure();
        path.AddLine(18.0f,8.0f,18.0f,9.0f);
        path.StartFigure();
        path.AddArc(16.9998f,17.0000f,4.0f,4.0f,-89.9943f,-61.9390f);
        path.AddLine(17.2350f,18.0590f,16.7650f,18.9410f);
        path.AddArc(13.0002f,16.0000f,4.0f,4.0f,28.0668f,61.9390f);
        path.AddLine(15.0f,20.0f,9.0f,20.0f);
        path.AddArc(6.9998f,16.0000f,4.0f,4.0f,89.9943f,61.9390f);
        path.AddLine(7.2350f,18.9410f,6.7650f,18.0590f);
        path.AddArc(3.0002f,17.0000f,4.0f,4.0f,-28.0668f,-61.9390f);
        path.AddLine(5.0f,17.0f,4.0f,17.0f);
        path.AddArc(2.0f,13.0f,4.0f,4.0f,90.0f,90.0f);
        path.AddLine(2.0f,15.0f,2.0f,6.0f);
        path.AddArc(2.0f,4.0f,4.0f,4.0f,180.0f,90.0f);
        path.AddLine(4.0f,4.0f,20.0f,4.0f);
        path.AddArc(18.0f,4.0f,4.0f,4.0f,-90.0f,90.0f);
        path.AddLine(22.0f,6.0f,22.0f,15.0f);
        path.AddArc(18.0f,13.0f,4.0f,4.0f,0.0f,90.0f);
        path.CloseFigure();
        path.StartFigure();
        path.AddLine(6.0f,8.0f,6.0f,9.0f);
        break;
    }
    Gdiplus::Color ink(255,GetRValue(color),GetGValue(color),GetBValue(color));
    Gdiplus::Pen stroke(ink,icon==Icon::Grip ? 2.f : 1.9f);
    stroke.SetLineJoin(Gdiplus::LineJoinRound);
    stroke.SetLineCap(Gdiplus::LineCapRound,Gdiplus::LineCapRound,Gdiplus::DashCapRound);
    if (fill) {
        Gdiplus::SolidBrush brush(ink);
        g.FillPath(&brush,&path);
    }
    g.DrawPath(&stroke,&path);
}

struct Menu {
    ULONG_PTR graphicsToken=0;
    bool wifi=false;
    HWND window{};
    vector<Profile> items;
    wstring adapter, current, favorite;
    Theme theme=Theme::Normal;
    bool glass=false, material=false, animations=true;
    int opacity=55;
    ULONGLONG opened=0;

    // Neutral surfaces keep the hue of the desktop in both themes.
    DWORD surface() const { return dark ? 0x141414 : 0xfafafa; }
    DWORD raised() const { return dark ? 0x303030 : 0xe6e6e6; }
    DWORD selection() const { return dark ? 0x424242 : 0xd8d8d8; }
    DWORD rim() const { return dark ? 0x717171 : 0xbcbcbc; }

    static DWORD neutral(unsigned gray,unsigned alpha) {
        return (alpha<<24) | ((gray*alpha/255)*0x010101u);
    }
    void preparePixels(DWORD* pixels,int cx,int cy) const {
        const unsigned a=MulDiv(std::clamp(opacity,25,100),255,100);
        const auto bg=surface(), hover=raised(), selected=selection(), edge=rim();
        for (int y=0;y<cy;++y) {
            // A subtle top reflection, with the same transparency across each row.
            unsigned shine=unsigned(12*(cy-y)/cy);
            auto base=neutral(dark ? 10+shine : 255-shine/3,a);
            auto over=neutral(dark ? 38+shine : 227+shine,a);
            auto activeRow=neutral(dark ? 55+shine : 211+shine,a);
            auto border=neutral(dark ? 255 : 0,(dark ? 44 : 28)+shine*3);
            for (int x=0;x<cx;++x) {
                DWORD& pixel=pixels[y*cx+x];
                DWORD rgb=pixel&0xffffff;
                pixel=rgb==bg ? base : rgb==hover ? over : rgb==selected ? activeRow :
                      rgb==edge ? border : (rgb|0xff000000);
            }
        }
        // Clip the four corners in the bitmap, including the outer border.
        int radius=(std::min)({px(11),cx/2,cy/2});
        for (int y=0;y<radius;++y) for (int x=0;x<radius;++x) {
            int dx=2*(radius-x)-1, dy=2*(radius-y)-1;
            if (dx*dx+dy*dy>4*radius*radius) {
                pixels[y*cx+x]=pixels[y*cx+cx-1-x]=0;
                pixels[(cy-1-y)*cx+x]=pixels[(cy-1-y)*cx+cx-1-x]=0;
            }
        }
    }

    bool enableMaterial() const {
        BOOL useDark=dark;
        DwmSetWindowAttribute(window,DWMWA_USE_IMMERSIVE_DARK_MODE,&useDark,sizeof(useDark));
        DWM_SYSTEMBACKDROP_TYPE type=theme==Theme::Acrylic ? DWMSBT_TRANSIENTWINDOW :
            theme==Theme::MicaAlt ? DWMSBT_TABBEDWINDOW : DWMSBT_MAINWINDOW;
        if (FAILED(DwmSetWindowAttribute(window,DWMWA_SYSTEMBACKDROP_TYPE,&type,sizeof(type))))
            return false;
        MARGINS full{-1,-1,-1,-1};
        if (FAILED(DwmExtendFrameIntoClientArea(window,&full))) {
            type=DWMSBT_NONE;
            DwmSetWindowAttribute(window,DWMWA_SYSTEMBACKDROP_TYPE,&type,sizeof(type));
            return false;
        }
        DWM_WINDOW_CORNER_PREFERENCE corner=DWMWCP_ROUND;
        DwmSetWindowAttribute(window,DWMWA_WINDOW_CORNER_PREFERENCE,&corner,sizeof(corner));
        return true;
    }

    void prepareMaterial(DWORD* pixels,int count) const {
        // The extended frame reveals the system material under zero-alpha pixels.
        for (int i=0;i<count;++i) {
            DWORD rgb=pixels[i]&0xffffff;
            if (rgb==surface() || rgb==rim()) pixels[i]=0;
            else if (rgb==raised()) pixels[i]=neutral(dark ? 255 : 0,22);
            else if (rgb==selection()) pixels[i]=neutral(dark ? 255 : 0,40);
            else pixels[i]=rgb|0xff000000;
        }
    }

    // One nonblocking UDP query per distinct primary. Results follow the IP on reorder.
    struct Probe {
        wstring ip;
        SOCKET socketId=INVALID_SOCKET;
        unsigned short id=0;
        std::chrono::steady_clock::time_point sent{};
        wstring value=L"Error";
    };
    vector<Probe> probes;
    DWORD interfaceIndex=0;
    bool winsock=false, autoMeasure=true;
    static constexpr UINT replyMessage=WM_APP+731;
    // Standard recursive A query for example.com, with a per-request transaction ID.
    static constexpr unsigned char question[]={
        0,0,1,0,0,1,0,0,0,0,0,0,7,'e','x','a','m','p','l','e',3,'c','o','m',0,0,1,0,1
    };
    static bool matches(const unsigned char* data,int length,unsigned short id) {
        return length>=int(sizeof(question)) && data[0]==(id>>8) && data[1]==(id&255) &&
            (data[2]&0xf8)==0x80 && data[4]==0 && data[5]==1 &&
            !memcmp(data+12,question+12,sizeof(question)-12);
    }
    static void finish(Probe& p) {
        if (p.socketId!=INVALID_SOCKET) {
            closesocket(p.socketId);
            p.socketId=INVALID_SOCKET;
        }
    }
    bool measuring() const {
        return std::any_of(probes.begin(),probes.end(),[](auto& p){return p.socketId!=INVALID_SOCKET;});
    }
    void cancelMeasurements() {
        if (window) KillTimer(window,2);
        for (auto& p:probes) finish(p);
        if (winsock) { WSACleanup(); winsock=false; }
    }
#ifdef DNS_TEST
    unsigned short queryPort=53;
#else
    static constexpr unsigned short queryPort=53;
#endif
    void measure() {
        if (!window || adapter.empty() || measuring() || items.empty()) return;
        probes.clear();
        probes.reserve(items.size());
        WSADATA info{};
        if (!winsock) winsock=WSAStartup(MAKEWORD(2,2),&info)==0;
        for (const auto& item:items) {
            auto ip=item.ips.substr(0,item.ips.find(L','));
            if (std::any_of(probes.begin(),probes.end(),[&](auto& p){return p.ip==ip;})) continue;
            probes.push_back({ip});
            auto& p=probes.back();
            sockaddr_in addr{};
            addr.sin_family=AF_INET;
            addr.sin_port=htons(queryPort);
            if (!winsock || InetPtonW(AF_INET,ip.c_str(),&addr.sin_addr)!=1) continue;
            p.socketId=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
            if (p.socketId==INVALID_SOCKET) continue;
            DWORD nic=htonl(interfaceIndex);
            if ((nic && setsockopt(p.socketId,IPPROTO_IP,IP_UNICAST_IF,
                                  reinterpret_cast<const char*>(&nic),sizeof(nic))) ||
                WSAAsyncSelect(p.socketId,window,replyMessage,FD_READ) ||
                connect(p.socketId,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))) {
                finish(p);
                continue;
            }
            unsigned char packet[sizeof(question)];
            memcpy(packet,question,sizeof(packet));
            p.sent=std::chrono::steady_clock::now();
            p.id=static_cast<unsigned short>(p.sent.time_since_epoch().count() ^ p.socketId);
            packet[0]=p.id>>8;
            packet[1]=p.id&255;
            if (send(p.socketId,reinterpret_cast<const char*>(packet),sizeof(packet),0)!=sizeof(packet))
                finish(p);
            else p.value=L"\u2026";
        }
        if (measuring() && !SetTimer(window,2,100,nullptr)) {
            for (auto& p:probes) if (p.socketId!=INVALID_SOCKET) p.value=L"Error";
            cancelMeasurements();
        }
        InvalidateRect(window,nullptr,FALSE);
    }
    void receive(SOCKET id) {
        if (id==INVALID_SOCKET) return;
        for (auto& p:probes) if (p.socketId==id) {
            unsigned char data[4096];
            int n=recv(id,reinterpret_cast<char*>(data),sizeof(data),0);
            if (n==SOCKET_ERROR && WSAGetLastError()==WSAEWOULDBLOCK) return;
            if (n>=0 && !matches(data,n,p.id)) return;
            auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now()-p.sent).count();
            if (ms>=2000) p.value=L"Timeout";
            else if (n<int(sizeof(question)+12) || (data[3]&15) || (data[2]&2) || !(data[6] || data[7])) p.value=L"Error";
            else p.value=ms ? std::to_wstring(ms)+L" ms" : L"<1 ms";
            finish(p);
            if (!measuring()) KillTimer(window,2);
            InvalidateRect(window,nullptr,FALSE);
            return;
        }
    }
    void expire() {
        auto now=std::chrono::steady_clock::now();
        for (auto& p:probes) if (p.socketId!=INVALID_SOCKET && now-p.sent>=std::chrono::seconds(2)) {
            finish(p);
            p.value=L"Timeout";
            InvalidateRect(window,nullptr,FALSE);
        }
        if (!measuring()) KillTimer(window,2);
    }
    void requestBlur() const {
        // Optional compositor effect. Do not overlay a second opaque acrylic tint.
        struct Accent { int state, flags; DWORD color; int animation; };
        struct Data { int attribute; void* data; SIZE_T size; };
        using SetAttribute=BOOL(WINAPI*)(HWND,Data*);
        auto set=reinterpret_cast<SetAttribute>(GetProcAddress(
            GetModuleHandleW(L"user32.dll"),"SetWindowCompositionAttribute"));
        Accent blur{3,0,0,0}; // ACCENT_ENABLE_BLURBEHIND
        Data data{19,&blur,sizeof(blur)}; // WCA_ACCENT_POLICY
        if (set) set(window,&data);
    }
    bool active{}, busy{}, dark{};
    int dpi = 96, offset = 0, visible = 3, hot = 0, pressed = 0, target = -1, focus = -1;
    static constexpr int width = 312, top = 62, row = 50;
    static constexpr int button=36, buttonY=11, tools=width-10-3*button;
    int command(int slot) const {
        if (slot==2) return moreSettings;
        if (adapter.empty()) return 0;
        if (slot==1) return count() && !measuring() ? refreshLatency : 0;
        if (slot!=0 || busy) return 0;
        if (active) return restore;
        return current!=favorite && profileIndex(items,favorite)<items.size() ? play : 0;
    }
    int bottom() const { return top + visible*row; }
    int height() const { return bottom()+9; }
    int px(int n) const { return MulDiv(n,dpi,96); }
    int count() const { return (int)items.size(); }
    void (*action)(int,int) = nullptr;

    int hit(int x,int y) const {
        if (x<6 || x>=width-6) return 0;
        if (y<top) {
            if (y<buttonY || y>=buttonY+button || x<tools || x>=tools+3*button) return 0;
            return command((x-tools)/button);
        }
        if (y<bottom()) {
            int i = offset+(y-top)/row;
            if (i >= count()) return 0;
            if (x>=width-41) return grip+i;
            if (x>=width-76) return star+i;
            return busy || adapter.empty() ? 0 : select+i;
        }
        return 0;
    }
    void paint(HDC dc) {
        const auto bg=surface(), hover=raised(), selected=selection();
        const auto fg=dark ? RGB(248,248,248) : RGB(24,24,24);
        const auto muted=dark ? RGB(196,196,196) : RGB(78,78,78);
        const auto soft=dark ? RGB(166,166,166) : RGB(100,100,100);
        const auto accent=dark ? RGB(114,230,175) : RGB(0,108,71);
        const auto amber=dark ? RGB(255,198,77) : RGB(173,106,0);
        auto symbol=[&](Icon icon,int cx,int cy,int size,COLORREF ink,bool fill=false) {
            const int d=px(size);
            drawIcon(dc,icon,px(cx)-d/2,px(cy)-d/2,d,ink,fill);
        };
        auto box = [&](int x,int y,int w,int h,int r,COLORREF color) {
            HBRUSH b=CreateSolidBrush(color);
            auto old=SelectObject(dc,b);
            RoundRect(dc,px(x),px(y),px(x+w),px(y+h),px(r*2),px(r*2));
            SelectObject(dc,old);
            DeleteObject(b);
        };
        auto label = [&](const wchar_t* s,int x,int y,int w,int h,int size,COLORREF color,
                         int weight=400,UINT align=DT_LEFT) {
            auto font=CreateFontW(-px(size),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
            auto old=SelectObject(dc,font);
            SetTextColor(dc,color);
            RECT rc{px(x),px(y),px(x+w),px(y+h)};
            DrawTextW(dc,s,-1,&rc,align|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
            SelectObject(dc,old);
            DeleteObject(font);
        };
        auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
        SetBkMode(dc,TRANSPARENT);
        box(0,0,width+1,height()+1,0,rim());
        box(1,1,width-1,height()-1,10,bg);
        label(L"DNS Switcher",17,7,tools-20,23,16,fg,600);
        const bool checking=measuring();
        const wchar_t* hint=busy ? L"Switching..." : adapter.empty() ? L"Offline" :
                            checking ? L"Measuring..." : adapter.c_str();
        const Icon actions[]={active ? Icon::Stop : Icon::Start,Icon::Reload,Icon::Gear};
        const wchar_t* tips[]={active ? L"Restore previous DNS" : L"Apply favorite DNS",
                               L"Refresh latency",L"Open Windhawk"};
        for (int n=0;n<3;++n) {
            int x=tools+n*button, id=command(n);
            bool over=(id && hot==id) || focus==count()+n;
            if (over) {
                box(x+2,buttonY+2,button-4,button-4,8,pressed==id ? selected : hover);
                if (id) hint=tips[n];
            }
            auto ink=!id ? soft : n==0 && !active ? accent : fg;
            symbol(actions[n],x+button/2,buttonY+button/2,n ? 18 : 15,ink,n==0);
        }
        symbol(wifi ? Icon::Wifi : Icon::Network,24,40,14,muted);
        label(hint,36,30,tools-35,19,12,muted);
        box(16,top-7,width-32,1,0,hover);
        if (!count()) label(L"Add profiles in Windhawk",18,top,width-36,row,14,muted);
        for (int n=0;n<visible && offset+n<count();++n) {
            int i=offset+n, y=top+n*row, mid=y+row/2-1;
            auto& item=items[i];
            bool on=item.ips==current;
            bool over=hot==select+i || focus==i;
            if (on || over) box(8,y,width-16,row-2,9,on || pressed==select+i ? selected : hover);
            symbol(on ? Icon::Checked : Icon::Circle,27,mid,on ? 18 : 14,on ? accent : soft);
            label(item.name.c_str(),46,y+5,width-188,21,14,busy || adapter.empty() ? muted : fg,600);
            auto primary=item.ips.substr(0,item.ips.find(L','));
            label(primary.c_str(),46,y+25,width-175,18,12,muted);
            auto result=std::find_if(probes.begin(),probes.end(),[&](auto& p){ return p.ip==primary; });
            const bool missing=result==probes.end();
            const bool error=!missing && (result->value==L"Timeout" || result->value==L"Error");
            auto ink=error ? (dark ? RGB(255,173,134) : RGB(159,56,16)) : on ? accent : muted;
            label(missing ? L"\u2014" : result->value.c_str(),width-140,y,56,row-2,12,ink,500,DT_RIGHT);
            bool fav=item.ips==favorite;
            if (hot==star+i || hot==grip+i)
                box(width-(hot==star+i ? 72 : 38),mid-14,28,28,7,on ? hover : selected);
            symbol(Icon::Star,width-58,mid,17,fav || hot==star+i ? amber : soft,fav);
            symbol(Icon::Grip,width-24,mid,16,hot==grip+i ? fg : soft);
            if (target==i && pressed>=grip) box(12,y+(i>pressed-grip ? row-3 : 0),width-24,3,1,accent);
        }
        if (count()>visible) box(width-6,top+offset*row*visible/count(),3,row*visible*visible/count(),1,muted);
        SelectObject(dc,pen);
    }
    void close() { if (window) DestroyWindow(window); }
    void invoke(int id,int dest=-1) {
        if (!id) return;
        if (id==refreshLatency) {
            measure();
            return;
        }
        if (id < star) close();
        if (action) action(id,dest);
    }
    void scroll(int d) {
        offset=std::clamp(offset+d,0,(std::max)(0,count()-visible));
        InvalidateRect(window,nullptr,FALSE);
    }
    static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR sub,DWORD_PTR data) noexcept {
        auto& m=*reinterpret_cast<Menu*>(data);
        try {
            switch(msg) {
            case replyMessage:
                m.receive(static_cast<SOCKET>(w));
                return 0;
            case WM_NCDESTROY:
                m.cancelMeasurements();
                if (m.graphicsToken) {
                    Gdiplus::GdiplusShutdown(m.graphicsToken);
                    m.graphicsToken=0;
                }
                m.window=nullptr;
                RemoveWindowSubclass(h,proc,sub);
                break;
            case WM_ACTIVATE:
                if (LOWORD(w)==WA_INACTIVE) PostMessageW(h,WM_CLOSE,0,0);
                return 0;
            case WM_ERASEBKGND: return 1;
            case WM_TIMER:
                if (w==2) { m.expire(); return 0; }
                if (w==1) {
                    if (GetTickCount64()-m.opened>=120) { KillTimer(h,1); m.opened=0; }
                    InvalidateRect(h,nullptr,FALSE);
                    return 0;
                }
                break;
            case WM_PAINT: {
                PAINTSTRUCT ps{};
                HDC dc=BeginPaint(h,&ps);
                HDC mem=CreateCompatibleDC(dc);
                int cx=m.px(width), cy=m.px(m.height());
                BITMAPINFO info{};
                auto& header=info.bmiHeader;
                header.biSize=sizeof(header);
                header.biWidth=cx;
                header.biHeight=-cy;
                header.biPlanes=1;
                header.biBitCount=32;
                void* bits=nullptr;
                auto bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
                if (!bitmap || !mem) {
                    if (mem) DeleteDC(mem);
                    if (bitmap) DeleteObject(bitmap);
                    EndPaint(h,&ps);
                    return 0;
                }
                auto old=SelectObject(mem,bitmap);
                try { m.paint(mem); } catch (...) {}
                if (m.glass) {
                    GdiFlush();
                    m.preparePixels(static_cast<DWORD*>(bits),cx,cy);
                    BYTE fade=m.opened ? BYTE(64+191*(std::min<ULONGLONG>)(120,GetTickCount64()-m.opened)/120) : 255;
                    BLENDFUNCTION blend{AC_SRC_OVER,0,fade,AC_SRC_ALPHA};
                    POINT origin{};
                    SIZE size{cx,cy};
                    if (!UpdateLayeredWindow(h,nullptr,nullptr,&size,mem,&origin,0,&blend,ULW_ALPHA)) {
                        m.glass=false;
                        SetWindowLongPtrW(h,GWL_EXSTYLE,GetWindowLongPtrW(h,GWL_EXSTYLE)&~WS_EX_LAYERED);
                        InvalidateRect(h,nullptr,FALSE);
                    }
                } else {
                    if (m.material) {
                        GdiFlush();
                        m.prepareMaterial(static_cast<DWORD*>(bits),cx*cy);
                    }
                    BitBlt(dc,0,0,cx,cy,mem,0,0,SRCCOPY);
                }
                SelectObject(mem,old);
                DeleteObject(bitmap);
                DeleteDC(mem);
                EndPaint(h,&ps);
                return 0;
            }
            case WM_MOUSEWHEEL:
                m.scroll(-GET_WHEEL_DELTA_WPARAM(w)/WHEEL_DELTA);
                m.hot=0;
                return 0;
            case WM_MOUSELEAVE:
                m.hot=0;
                InvalidateRect(h,nullptr,FALSE);
                return 0;
            case WM_CAPTURECHANGED:
                m.pressed=0;
                m.target=-1;
                InvalidateRect(h,nullptr,FALSE);
                return 0;
            case WM_MOUSEMOVE:
            case WM_LBUTTONDOWN:
            case WM_LBUTTONUP: {
                int x=MulDiv(GET_X_LPARAM(l),96,m.dpi), y=MulDiv(GET_Y_LPARAM(l),96,m.dpi);
                int id=m.hit(x,y);
                if (msg==WM_LBUTTONDOWN) {
                    if (id) { m.pressed=id; SetCapture(h); }
                } else if (msg==WM_LBUTTONUP) {
                    int start=m.pressed, dest=m.target;
                    if (GetCapture()==h) ReleaseCapture();
                    if (start>=grip) {
                        if (dest>=0 && dest!=start-grip && x>=0 && x<width && y>=top && y<m.bottom())
                            m.invoke(start,dest);
                    } else if (id==start) m.invoke(id);
                    return 0;
                } else {
                    TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,h,0};
                    TrackMouseEvent(&track);
                    SetCursor(LoadCursorW(nullptr,m.pressed>=grip || id>=grip ? IDC_SIZEALL : id ? IDC_HAND : IDC_ARROW));
                    if (m.pressed>=grip) {
                        if (y<top) m.scroll(-1);
                        if (y>=m.bottom()) m.scroll(1);
                        m.target=m.offset+std::clamp((y-top)/row,0,m.visible-1);
                    }
                    if (m.hot==id && m.focus<0 && m.pressed<grip) return 0;
                    m.hot=id;
                    m.focus=-1;
                }
                InvalidateRect(h,nullptr,FALSE);
                return 0;
            }
            case WM_KEYDOWN:
                if (w==VK_ESCAPE) m.close();
                else if (w==VK_UP || w==VK_DOWN || w==VK_TAB) {
                    int total=m.count()+3;
                    int step=w==VK_UP || (w==VK_TAB && GetKeyState(VK_SHIFT)<0) ? -1 : 1;
                    m.focus=(m.focus<0 ? (step>0 ? 0 : total-1) : (m.focus+step+total)%total);
                    m.hot=0;
                    if (m.focus<m.count()) m.offset=std::clamp(m.offset,m.focus-m.visible+1,m.focus);
                    InvalidateRect(h,nullptr,FALSE);
                } else if (m.focus>=0 && (w==VK_RETURN || w==VK_SPACE)) {
                    if (m.focus<m.count()) m.invoke(m.hit(w==VK_SPACE ? width-55 : 50,top+(m.focus-m.offset)*row+20));
                    else m.invoke(m.command(m.focus-m.count()));
                }
                return 0;
            }
        } catch (...) { PostMessageW(h,WM_CLOSE,0,0); return 0; }
        return DefSubclassProc(h,msg,w,l);
    }

    bool show(HWND owner,POINT pt,bool isDark) {
        dark=isDark;
        dpi=GetDpiForWindow(owner);
        if (!dpi) dpi=96;
        MONITORINFO mi{sizeof(mi)};
        if (!GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mi)) return false;
        auto work=mi.rcWork;
        visible=std::clamp((MulDiv(work.bottom-work.top,96,dpi)-top-29)/row,1,std::clamp(count(),1,7));
        int cx=px(width), cy=px(height());
        int x=std::clamp<int>(pt.x-cx/2,work.left,(std::max)(work.left,work.right-cx));
        int y=pt.y-cy-px(10);
        if (y<work.top) y=pt.y+px(10);
        y=std::clamp<int>(y,work.top,(std::max)(work.top,work.bottom-cy-px(6)));
        HIGHCONTRASTW hc{sizeof(hc)};
        bool effects=SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0) &&
                     !(hc.dwFlags&HCF_HIGHCONTRASTON);
        glass=effects && (theme==Theme::Transparent || theme==Theme::Frosted) && opacity<100;
        DWORD style=WS_EX_TOPMOST|WS_EX_TOOLWINDOW|(glass ? WS_EX_LAYERED : 0);
        window=CreateWindowExW(style,L"STATIC",L"DNS Switcher",
            WS_POPUP|SS_NOTIFY,x,y,cx,cy,owner,nullptr,GetModuleHandleW(nullptr),nullptr);
        if (!window || !SetWindowSubclass(window,proc,1,reinterpret_cast<DWORD_PTR>(this))) {
            close(); window=nullptr; return false;
        }
        Gdiplus::GdiplusStartupInput startup;
        if (Gdiplus::GdiplusStartup(&graphicsToken,&startup,nullptr)!=Gdiplus::Ok) {
            close();
            return false;
        }
        material=effects && (theme==Theme::Mica || theme==Theme::MicaAlt || theme==Theme::Acrylic) && enableMaterial();
        if (!material) {
            HRGN region=CreateRoundRectRgn(0,0,cx+1,cy+1,px(22),px(22));
            if (region && !SetWindowRgn(window,region,FALSE)) DeleteObject(region);
        }
        if (glass && theme==Theme::Frosted) requestBlur();
        opened=0;
        if (glass && animations && SetTimer(window,1,16,nullptr))
            opened=GetTickCount64();
        ShowWindow(window,SW_SHOW);
        InvalidateRect(window,nullptr,FALSE);
        UpdateWindow(window);
        SetForegroundWindow(window);
        SetFocus(window);
        if (autoMeasure) measure();
        return true;
    }
};
}
#ifndef DNS_TEST
#include <windhawk_utils.h>
#include <shellapi.h>
#include <thread>
#include <atomic>
#undef GetCurrentTime
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Controls.Primitives.h>
#include <winrt/Windows.UI.Xaml.Input.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.Xaml.Markup.h>
#include <winrt/Windows.UI.Xaml.Media.Animation.h>
using namespace winrt::Windows::UI::Xaml;
using namespace winrt::Windows::UI::Xaml::Controls;
using namespace winrt::Windows::UI::Xaml::Media;

// Taskbar bridge adapted from windhawk-ai-usage-panya v2 (MIT, see LICENSE).
using CTaskBand_GetTaskbarHost_t = void*(WINAPI*)(void*, void*);
using TaskbarHost_FrameHeight_t = int(WINAPI*)(void*);
using Std_Ref_Decref_t = void(WINAPI*)(void*);

static CTaskBand_GetTaskbarHost_t CTaskBand_GetTaskbarHost_Original = nullptr;
static TaskbarHost_FrameHeight_t TaskbarHost_FrameHeight_Original = nullptr;
static Std_Ref_Decref_t Std_Ref_Decref_Original = nullptr;
static void* CTaskBand_ITaskListWndSite_vftable = nullptr;

static HRESULT TryGetTaskbarElementAbi(HWND hTaskbarWnd, void** result) {
    *result = nullptr;
    void* taskbarHostSharedPtr[2]{};

    auto cleanup = [&]() {
        if (taskbarHostSharedPtr[1] && Std_Ref_Decref_Original) Std_Ref_Decref_Original(taskbarHostSharedPtr[1]);
    };

    HWND hTaskSwWnd = (HWND)GetPropW(hTaskbarWnd, L"TaskbandHWND");
    if (!hTaskSwWnd) return E_HANDLE;

    void* taskBand = (void*)GetWindowLongPtrW(hTaskSwWnd, 0);
    if (!taskBand) return E_POINTER;

    auto taskBandVftable = CTaskBand_ITaskListWndSite_vftable;
    auto getTaskbarHost = CTaskBand_GetTaskbarHost_Original;
    if (!taskBandVftable || !getTaskbarHost) return E_NOINTERFACE;

    void* taskBandForTaskListWndSite = taskBand;
    for (int i = 0; *(void**)taskBandForTaskListWndSite != taskBandVftable; i++) {
        if (i == 20) return E_NOINTERFACE;
        taskBandForTaskListWndSite = (void**)taskBandForTaskListWndSite + 1;
        if (!taskBandForTaskListWndSite) return E_POINTER;
    }

    getTaskbarHost(taskBandForTaskListWndSite, taskbarHostSharedPtr);
    if (!taskbarHostSharedPtr[0]) {
        cleanup();
        return E_POINTER;
    }

    size_t taskbarElementIUnknownOffset;

#if defined(_M_X64)
    {
        // 48:83EC 28 | sub rsp,28
        // 48:83C1 48 | add rcx,48
        const BYTE* b = (const BYTE*)TaskbarHost_FrameHeight_Original;
        if (b[0] == 0x48 && b[1] == 0x83 && b[2] == 0xEC && b[4] == 0x48 &&
            b[5] == 0x83 && b[6] == 0xC1 && b[7] <= 0x7F) {
            taskbarElementIUnknownOffset = b[7];
        } else {
            Wh_Log(L"Unsupported TaskbarHost::FrameHeight");
            cleanup();
            return E_NOINTERFACE;
        }
    }
#else
#error "Unsupported architecture"
#endif

    auto* taskbarElementIUnknown =
        *(IUnknown**)((BYTE*)taskbarHostSharedPtr[0] + taskbarElementIUnknownOffset);
    if (!taskbarElementIUnknown) {
        cleanup();
        return E_POINTER;
    }

    HRESULT hr = taskbarElementIUnknown->QueryInterface(winrt::guid_of<FrameworkElement>(), result);
    cleanup();
    if (FAILED(hr) && *result) {
        static_cast<IUnknown*>(*result)->Release();
        *result = nullptr;
    }

    return hr;
}

static XamlRoot GetTaskbarXamlRoot(HWND hTaskbarWnd) {
    if (!CTaskBand_ITaskListWndSite_vftable || !CTaskBand_GetTaskbarHost_Original ||
        !TaskbarHost_FrameHeight_Original) {
        return nullptr;
    }

    void* taskbarElementAbi = nullptr;
    if (FAILED(TryGetTaskbarElementAbi(hTaskbarWnd, &taskbarElementAbi)) || !taskbarElementAbi) return nullptr;

    FrameworkElement taskbarElement{nullptr};
    winrt::attach_abi(taskbarElement, taskbarElementAbi);
    auto result = taskbarElement ? taskbarElement.XamlRoot() : nullptr;
    return result;
}

static FrameworkElement FindChildByName(FrameworkElement const& root, std::wstring_view name, int depth = 32) {
    if (!root || depth == 0) return nullptr;
    int n = VisualTreeHelper::GetChildrenCount(root);
    for (int i = 0; i < n; ++i) {
        auto child = VisualTreeHelper::GetChild(root, i).try_as<FrameworkElement>();
        if (!child) continue;
        if (child.Name() == name) return child;
        if (auto found = FindChildByName(child, name, depth - 1)) return found;
    }
    return nullptr;
}

static bool HookTaskbarDllSymbols() {
    HMODULE h = LoadLibraryExW(L"taskbar.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!h) return false;

    WindhawkUtils::SYMBOL_HOOK taskbarDllHooks[] = {
        {{LR"(const CTaskBand::`vftable'{for `ITaskListWndSite'})"}, &CTaskBand_ITaskListWndSite_vftable},
        {{LR"(public: virtual class std::shared_ptr<class TaskbarHost> __cdecl CTaskBand::GetTaskbarHost(void)const )"}, &CTaskBand_GetTaskbarHost_Original},
        {{LR"(public: int __cdecl TaskbarHost::FrameHeight(void)const )"}, &TaskbarHost_FrameHeight_Original},
        {{LR"(public: void __cdecl std::_Ref_count_base::_Decref(void))"}, &Std_Ref_Decref_Original},
    };
    return WindhawkUtils::HookSymbols(h, taskbarDllHooks, ARRAYSIZE(taskbarDllHooks));
}

static wstring setting(const wstring& key) {
    auto s = Wh_GetStringSetting(key.c_str());
    wstring value(s);
    Wh_FreeStringSetting(s);
    return value;
}

static wstring stored(const wstring& key) {
    wchar_t buf[4096]{};
    Wh_GetStringValue(key.c_str(), buf, ARRAYSIZE(buf));
    return buf;
}

static vector<Profile> profiles;
static wstring alias, status, position;
static int fontSize, spacing, menuOpacity;
static wstring favorite;
static bool failed;
static dnsMenu::Theme menuTheme=dnsMenu::Theme::Normal;
static bool flush, autoLatency, animations;
static wstring appearance;
static void load() {
    position = setting(L"position");
    fontSize = std::clamp(Wh_GetIntSetting(L"fontSize"),9,18);
    spacing = std::clamp(Wh_GetIntSetting(L"spacing"),0,24);
    failed=false;
    profiles.clear();
    status.clear();
    alias = setting(L"adapter");
    flush = Wh_GetIntSetting(L"flush");
    menuTheme=dnsMenu::parseTheme(setting(L"menuTheme"));
    autoLatency=Wh_GetIntSetting(L"autoLatency");
    appearance=setting(L"appearance");
    menuOpacity=Wh_GetIntSetting(L"menuOpacity");
    if (!menuOpacity) menuOpacity=55;
    menuOpacity=std::clamp(menuOpacity,25,100);
    const auto mode=setting(L"motion");
    animations=mode==L"system" ? motionAllowed() : mode!=L"disabled";
    bool nativeList=false;
    for (int i=0;i<32;++i) {
        auto prefix=L"dnsProfiles["+std::to_wstring(i)+L"].";
        auto name=setting(prefix+L"name"), addresses=setting(prefix+L"addresses");
        if (name.empty() && addresses.empty()) continue;
        nativeList=true;
        if (!addNamedProfile(profiles,name,addresses))
            status=L"Check DNS profile "+std::to_wstring(i+1);
    }
    // Once the native list is in use, deleting every entry must not revive old rows.
    bool migrated=Wh_GetIntValue(L"nativeProfiles",0)!=0;
    if (nativeList && !migrated) Wh_SetIntValue(L"nativeProfiles",1);
    if (!nativeList && !migrated) {
        // Older installations have nested fields. Never mix stale rows into an edited list.
        bool compact=false;
        for (int i=0;i<32;++i) {
            auto row=setting(L"servers["+std::to_wstring(i)+L"]");
            if (trimField(row).empty()) continue;
            compact=true;
            if (!addProfileRow(profiles,row))
                status=L"Check DNS profile "+std::to_wstring(i+1);
        }
        if (!compact) {
            for (int i=0;i<32;++i) {
                auto key=L"profiles["+std::to_wstring(i)+L"].";
                auto name=setting(key+L"name"), a=setting(key+L"primary"), b=setting(key+L"secondary");
                if (name.empty() && a.empty() && b.empty()) break;
                if (!addProfile(profiles,name,a,b)) status=L"Check saved DNS profiles";
            }
        }
    }
    prioritize(profiles, stored(L"order"));
    favorite=stored(L"favorite");
    if (!profiles.empty() && profileIndex(profiles,favorite)==profiles.size()) {
        favorite=profiles.front().ips;
        Wh_SetStringValue(L"favorite",favorite.c_str());
    }
}

struct Adapter {
    wstring id, name, current, original, effective;
    bool active = false;
    DWORD index=0;
    bool wifi=false;
};

static Adapter inspect() {
    ULONG index = 0;
    if (alias.empty() && GetBestInterface(htonl(0x01010101), &index)) return {};
    ULONG size = 16384;
    vector<BYTE> bytes(size);
    for (int n = 0; n < 3; ++n) {
        auto head = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(bytes.data());
        auto err = GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_MULTICAST |
            GAA_FLAG_SKIP_ANYCAST, nullptr, head, &size);
        if (err == ERROR_BUFFER_OVERFLOW) { bytes.resize(size); continue; }
        if (err) return {};
        for (auto p = head; p; p = p->Next) {
            if (p->OperStatus != IfOperStatusUp || p->IfType == IF_TYPE_SOFTWARE_LOOPBACK ||
                (alias.empty() ? index != p->IfIndex : _wcsicmp(alias.c_str(), p->FriendlyName))) continue;
            GUID guid{};
            wchar_t id[40]{};
            if (ConvertInterfaceLuidToGuid(&p->Luid, &guid) || !StringFromGUID2(guid,id,40)) return {};
            auto key = wstring(L"SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\") + id;
            wchar_t raw[1024]{};
            DWORD len = sizeof(raw);
            auto rc = RegGetValueW(HKEY_LOCAL_MACHINE,key.c_str(),L"NameServer",RRF_RT_REG_SZ,
                                   nullptr,raw,&len);
            if (rc && rc != ERROR_FILE_NOT_FOUND) return {};
            auto current = normalize(raw);
            if (!current) return {};
            Adapter a{id,p->FriendlyName,*current,{},{}};
            a.index=p->IfIndex;
            a.wifi=p->IfType==IF_TYPE_IEEE80211;
            for (auto d = p->FirstDnsServerAddress; d; d = d->Next) {
                auto addr = reinterpret_cast<sockaddr_in*>(d->Address.lpSockaddr);
                wchar_t ip[16]{};
                if (addr && addr->sin_family == AF_INET &&
                    InetNtopW(AF_INET,&addr->sin_addr,ip,16)) {
                    if (!a.effective.empty()) a.effective += L", ";
                    a.effective += ip;
                }
            }
            auto record = stored(id);
            auto first = record.find(L'|'), last = record.rfind(L'|');
            if (first < last && managed(*current, record.substr(first+1,last-first-1),
                                        record.substr(last+1))) {
                a.original = record.substr(0,first);
                a.active = normalize(a.original) == a.original;
            }
            return a;
        }
        break;
    }
    return {};
}

static DWORD change(const Adapter& a, const wstring& target, bool clearCache) {
    // Only canonical GUIDs and validated IPv4 lists enter the elevated command.
    wchar_t dir[MAX_PATH]{};
    if (!GetSystemDirectoryW(dir,MAX_PATH)) return 1;
    auto exe = wstring(dir) + L"\\WindowsPowerShell\\v1.0\\powershell.exe";
    wstring cmd = L"-NoLogo -NoProfile -NonInteractive -Command \""
        L"$ErrorActionPreference='Stop';try{"
        L"$id='" + a.id + L"';"
        L"$nic=@(Get-NetAdapter -IncludeHidden | Where-Object {[guid]$_.InterfaceGuid -eq [guid]$id});"
        L"if($nic.Count -ne 1 -or $nic[0].Status -ne 'Up'){exit 2};"
        L"$path='HKLM:\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\'+$id;"
        L"$old=[string](Get-ItemProperty -LiteralPath $path).NameServer;"
        L"if(($old.Trim() -replace '[,\\s]+',',') -ne '" + a.current + L"'){exit 3};"
        L"$dns=Get-DnsClientServerAddress -InterfaceIndex $nic[0].ifIndex -AddressFamily IPv4;"
        L"if(!$dns){exit 4};Set-DnsClientServerAddress -InputObject $dns ";
    cmd += target.empty() ? L"-ResetServerAddresses;" : L"-ServerAddresses ('" + target + L"' -split ',');";
    if (clearCache) cmd += L"Clear-DnsClientCache;";
    cmd += L"exit 0}catch{exit 1}\"";
    SHELLEXECUTEINFOW s{sizeof(s)};
    s.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
    s.lpVerb = L"runas";
    s.lpFile = exe.c_str();
    s.lpDirectory = dir;
    s.lpParameters = cmd.c_str();
    s.nShow = SW_HIDE;
    if (!ShellExecuteExW(&s)) return GetLastError();
    DWORD result = 1;
    if (s.hProcess) {
        WaitForSingleObject(s.hProcess,INFINITE);
        GetExitCodeProcess(s.hProcess,&result);
        CloseHandle(s.hProcess);
    }
    return result;
}

static Panel tray{nullptr};
static ColumnDefinition column{nullptr};
static Button tile{nullptr};
static dnsMenu::Menu popup;
static wstring menuAdapterId;
static HWND menuOwner;
static bool darkTheme() {
    return tile.ActualTheme() != ElementTheme::Light;
}
static UINT showMenu, tick;
static winrt::event_token left, right;
static std::thread job;
static std::atomic<DWORD> result{STILL_ACTIVE};
static Adapter before;
static wstring wanted;
static bool restoring;

static wstring lastLabel, lastTip;
static Animation::Storyboard motion{nullptr};
static bool lastOn=false;
static void stopMotion() {
    if (motion) { motion.Stop(); motion=nullptr; }
}
static Animation::Storyboard pressMotion{nullptr};
static int64_t pressedToken=0;

// Sample the preview's curves once per transition. XAML interpolates between
// samples, so the taskbar thread never needs to schedule individual frames.
template<typename Target, typename Curve>
static void addCurve(Animation::Storyboard const& board, Target const& target,
                     const wchar_t* property, int delay, int duration, Curve value) {
    Animation::DoubleAnimationUsingKeyFrames anim;
    auto frame=[&](int ms,double v) {
        Animation::LinearDoubleKeyFrame key;
        key.KeyTime(Animation::KeyTime{std::chrono::milliseconds(ms)});
        key.Value(v);
        anim.KeyFrames().Append(key);
    };
    if (delay) frame(0,value(0.0));
    for (int ms=0;ms<duration;ms+=12)
        frame(delay+ms,value(double(ms)/duration));
    frame(delay+duration,value(1.0));
    Animation::Storyboard::SetTarget(anim,target);
    Animation::Storyboard::SetTargetProperty(anim,property);
    board.Children().Append(anim);
}

static double halfWave(double t) {
    return t<=0 || t>=1 ? 0.0 : std::sin(3.141592653589793*t);
}

static void pressPill() {
    if (!animations || !tile || !tile.Content()) return;
    auto scale=tile.Content().as<Grid>().RenderTransform().as<ScaleTransform>();
    if (pressMotion) pressMotion.Stop();
    pressMotion=Animation::Storyboard();
    auto compress=[](double t) { return 1.0-0.065*halfWave(t); };
    addCurve(pressMotion,scale,L"ScaleX",0,150,compress);
    addCurve(pressMotion,scale,L"ScaleY",0,150,compress);
    pressMotion.Begin();
}

using PillColor = winrt::Windows::UI::Color;
static void createPill(bool on, bool dark, PillColor track, PillColor face) {
    Grid line;
    line.Height(28);
    line.CornerRadius({14,14,14,14});
    line.Background(SolidColorBrush(track));
    TextBlock label;
    label.Text(L"DNS");
    label.FontWeight({600});
    label.FontSize(fontSize);
    label.Foreground(SolidColorBrush(dark ? PillColor{255,255,255,255} : PillColor{255,17,24,32}));
    label.HorizontalAlignment(HorizontalAlignment::Center);
    label.VerticalAlignment(VerticalAlignment::Center);
    // Leave a 4 px inner gap and 8 px at the curved outer end.
    label.Measure({256,28});
    const double travel=std::ceil(label.DesiredSize().Width)+12;
    line.Width(28+travel);
    line.RenderTransformOrigin({0.5f,0.5f});
    line.RenderTransform(ScaleTransform());
    TranslateTransform caption;
    caption.X(on ? -12.0 : 12.0);
    label.RenderTransform(caption);
    line.Children().Append(label);
    // Lucide globe at a 24-unit viewBox. Load only the fixed markup bundled here.
    auto globe=Markup::XamlReader::Load(LR"xml(
<Viewbox xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation">
    <Path Width="24" Height="24" Stroke="#162B32"
          StrokeThickness="1.9" StrokeStartLineCap="Round" StrokeEndLineCap="Round" StrokeLineJoin="Round"
          Data="M2,12 A10,10 0 1 0 22,12 A10,10 0 1 0 2,12 M12,2 A14.5,14.5 0 0 0 12,22 A14.5,14.5 0 0 0 12,2 M2,12 H22"/>
</Viewbox>)xml").as<Viewbox>();
    globe.Width(26);
    globe.Height(26);
    globe.RenderTransformOrigin({0.5f,0.5f});
    globe.RenderTransform(RotateTransform());
    Border thumb;
    thumb.Width(28);
    thumb.Height(28);
    thumb.CornerRadius({14,14,14,14});
    thumb.Background(SolidColorBrush(face));
    thumb.HorizontalAlignment(HorizontalAlignment::Left);
    thumb.VerticalAlignment(VerticalAlignment::Center);
    thumb.Padding({1,1,1,1});
    thumb.Child(globe);
    TranslateTransform offset;
    offset.X(on ? travel : 0);
    thumb.RenderTransform(offset);
    line.Children().Append(thumb);
    tile.Content(line);

}

static HWND pillHost=nullptr;
static switchMotion::State sequence;
static const UINT_PTR phaseTimer=reinterpret_cast<UINT_PTR>(&sequence);
static void schedulePhase() {
    if (pillHost) KillTimer(pillHost,phaseTimer);
    if (sequence.delay() && (!pillHost || !SetTimer(pillHost,phaseTimer,sequence.delay(),nullptr)))
        sequence.phase=switchMotion::Phase::idle;
}

static void renderPill(bool on, bool available) {
    const bool dark=darkTheme(), switching=job.joinable();
    const bool sliding=switching && sequence.phase==switchMotion::Phase::slide;
    const bool busy=switching && !sliding;
    // Move toward the requested position while retaining the previous color.
    if (switching) on=sequence.target;
    const bool green=sliding ? sequence.from : on;
    wstring key=on ? L"on" : L"off";
    key+=sliding ? L"/sliding" : busy ? L"/busy" : !available ? L"/error" : L"/ready";
    key+=dark ? L"/dark" : L"/light";
    if (lastLabel==key) return;
    using Color = winrt::Windows::UI::Color;
    const auto track=busy ? (dark ? Color{216,144,78,6} : Color{160,255,186,62}) :
        !available ? (dark ? Color{220,162,44,51} : Color{144,255,127,127}) :
        green ? (dark ? Color{217,4,113,80} : Color{158,60,210,151}) :
        dark ? Color{45,255,255,255} : Color{32,0,0,0};
    const auto face=busy ? Color{255,255,226,162} : !available ? Color{255,255,203,202} :
        green ? Color{255,163,250,210} : Color{255,232,236,241};
    // Keep the same visual tree through busy, completion and theme changes.
    auto content=tile.Content();
    auto line=content ? content.try_as<Grid>() : nullptr;
    if (!line) {
        createPill(on,dark,track,face);
        lastOn=on;
        lastLabel=key;
        return;
    }
    auto label=line.Children().GetAt(0).as<TextBlock>();
    auto thumb=line.Children().GetAt(1).as<Border>();
    auto offset=thumb.RenderTransform().as<TranslateTransform>();
    auto caption=label.RenderTransform().as<TranslateTransform>();
    const bool animate=animations;
    BrushTransition blend{nullptr};
    if (animate) {
        blend=BrushTransition();
        blend.Duration(std::chrono::milliseconds(busy ? 120 : 235));
    }
    line.BackgroundTransition(blend);
    thumb.BackgroundTransition(blend);
    line.Background(SolidColorBrush(track));
    thumb.Background(SolidColorBrush(face));
    label.Foreground(SolidColorBrush(dark ? PillColor{255,255,255,255} : PillColor{255,17,24,32}));

    // A color change alone must not interrupt an in-flight slide.
    if (on!=lastOn || !animate) {
        auto spin=thumb.Child().RenderTransform().as<RotateTransform>();
        const double x=offset.X(), textX=caption.X(), angle=spin.Angle();
        stopMotion();
        const double end=on ? line.Width()-28 : 0;
        const double textEnd=on ? -12.0 : 12.0;
        offset.X(end);
        caption.X(textEnd);
        spin.Angle(0);
        if (animate) {
            motion=Animation::Storyboard();
            auto spring=[](double t) {
                const double r=1-t;
                return 1-r*r*r*(1+3*t)*std::cos(4.35*t);
            };
            addCurve(motion,offset,L"X",0,switchMotion::slideMs,[&](double t) {
                return x+(end-x)*spring(t);
            });
            addCurve(motion,caption,L"X",34,330,[&](double t) {
                return textX+(textEnd-textX)*spring(t);
            });
            addCurve(motion,spin,L"Angle",0,switchMotion::slideMs,[&](double t) {
                const double turn=20*halfWave(1.5*t)-4*halfWave((t-0.62)/0.38);
                return angle*(1-t)+(on ? turn : -turn);
            });
            motion.Begin();
        }
    }
    lastOn=on;
    lastLabel=key;
}

static void refresh() {
    // Completion messages and the regular poll cannot skip either visual phase.
    if (job.joinable() && sequence.delay()) {
        renderPill(sequence.target,true);
        return;
    }
    bool finished = job.joinable() && result != STILL_ACTIVE;
    if (finished && result==ERROR_CANCELLED) {
        auto previous=confirmedRecord(before.active,before.original,before.current);
        if (!Wh_SetStringValue(before.id.c_str(),previous.c_str()))
            Wh_Log(L"Could not clear cancelled DNS request");
    }
    auto a = inspect();
    if (finished) {
        job.join();
        popup.close();
        failed=result!=ERROR_CANCELLED && (a.id!=before.id || a.current!=wanted || result!=0);
        if (result==ERROR_CANCELLED) status=L"Cancelled";
        else if (a.id != before.id) status = L"Adapter changed. Check DNS.";
        else if (a.current == wanted) {
            status = result == 0 ? L"DNS updated" : L"Check DNS and cache";
            auto settled=confirmedRecord(!restoring,before.active ? before.original : before.current,wanted);
            Wh_SetStringValue(a.id.c_str(), settled.c_str());
            a.active=!restoring;
        } else {
            status=L"DNS change failed";
            if (a.current==before.current) {
                auto previous=confirmedRecord(before.active,before.original,before.current);
                if (!Wh_SetStringValue(before.id.c_str(),previous.c_str()))
                    Wh_Log(L"Could not clear failed DNS request");
            }
        }
    }
    size_t fav=profileIndex(profiles,favorite), match=profileIndex(profiles,a.current);
    bool fast=match<profiles.size() && match==fav;
    renderPill(a.active,!a.id.empty() && !failed);
    auto current=a.id.empty() ? L"Unavailable" : a.current.empty() ? L"Automatic (DHCP)" :
        match<profiles.size() ? profiles[match].name : wstring(L"Custom DNS");
    wstring tip=L"DNS Switcher\nAdapter: "+(a.id.empty() ? wstring(L"Unavailable") : a.name);
    tip+=L"\nCurrent: "+current;
    auto servers=normalize(a.effective).value_or(L"");
    if (servers.empty()) servers=a.current;
    auto split=servers.find(L',');
    tip+=L"\nPrimary: "+(servers.empty() ? wstring(L"-") : servers.substr(0,split));
    tip+=L"\nSecondary: "+(split==wstring::npos ? wstring(L"-") : servers.substr(split+1));
    tip+=L"\nFavorite: "+(fav<profiles.size() ? profiles[fav].name : wstring(L"None"));
    if (popup.window && (popup.current!=a.current || menuAdapterId!=a.id)) popup.close();
    if (fast && !a.active) tip += L"\nAlready configured outside DNS Switcher";
    if (!status.empty()) tip += L"\n" + status;
    if (tip != lastTip) {
        ToolTipService::SetToolTip(tile,winrt::box_value(tip));
        lastTip = tip;
    }
}

static void apply(size_t index, bool toggle, bool restore = false) {
    if (job.joinable()) return;
    auto a = inspect();
    const bool revert=restore || (toggle && a.active);
    if (a.id.empty() || (revert ? !a.active : index >= profiles.size())) return;
    failed=false;
    restoring=revert;
    wanted = restoring ? a.original : profiles[index].ips;
    // Selecting the saved static profile from the menu also ends the override.
    if (a.active && wanted==a.original) restoring=true;
    if (wanted == a.current) {
        status = L"Already set on this adapter";
        refresh();
        return;
    }
    auto record = (a.active ? a.original : a.current) + L"|" +
        (a.active ? tracked(a.current) : L"") + L"|" + (restoring ? L"" : tracked(wanted));
    if (!Wh_SetStringValue(a.id.c_str(), record.c_str())) {
        failed=true;
        status = L"Could not save previous DNS";
        refresh();
        return;
    }
    before = a;
    result = STILL_ACTIVE;
    status = L"Switching…";
    job = std::thread([a, target=wanted, clear=flush] {
        auto hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        try { result = change(a,target,clear); } catch (...) { result = 1; }
        if (SUCCEEDED(hr)) CoUninitialize();
        // Update the switch immediately instead of waiting for the 2 s poll.
        HWND taskbar=FindWindowW(L"Shell_TrayWnd",nullptr);
        DWORD pid=0;
        if (taskbar && GetWindowThreadProcessId(taskbar,&pid) && pid==GetCurrentProcessId())
            PostMessageW(taskbar,tick,0,0);
    });
    sequence.begin(a.active,restoring,animations);
    schedulePhase();
    renderPill(a.active,true);
}

// Resolve the launcher from the loaded Engine\<version>\64\windhawk.dll.
static bool openWindhawk(HWND owner) {
    wchar_t path[MAX_PATH];
    auto engine = GetModuleHandleW(L"windhawk.dll");
    if (!engine) return false;
    DWORD n = GetModuleFileNameW(engine,path,ARRAYSIZE(path));
    if (!n || n >= ARRAYSIZE(path)) return false;
    wstring file(path,n);
    auto pos = file.rfind(L"\\Engine\\");
    if (pos == wstring::npos) return false;
    auto dir = file.substr(0,pos);
    auto exe = dir + L"\\windhawk.exe";
    return reinterpret_cast<INT_PTR>(ShellExecuteW(owner,L"open",exe.c_str(),
        nullptr,dir.c_str(),SW_SHOWNORMAL)) > 32;
}

static void menuAction(int id,int dest) {
    if (!tile) return;
    if (id == dnsMenu::moreSettings) {
        status = openWindhawk(menuOwner) ? L"DNS Switcher > Details > Settings" : L"Could not open Windhawk";
    } else if (id >= dnsMenu::grip) {
        int from=id-dnsMenu::grip, to=dest;
        if (from==to) return;
        auto order = dnsMenu::movedOrder(profiles,from,to);
        if (order.empty()) return;
        if (Wh_SetStringValue(L"order",order.c_str())) {
            prioritize(profiles,order);
            popup.items=profiles;
            popup.scroll(to<popup.offset ? to-popup.offset : 0);
        } else status=L"Cannot save order";
    } else if (id >= dnsMenu::star) {
        size_t index=id-dnsMenu::star;
        if (index>=profiles.size()) return;
        if (Wh_SetStringValue(L"favorite",profiles[index].ips.c_str())) {
            popup.favorite=favorite=profiles[index].ips;
            InvalidateRect(popup.window,nullptr,FALSE);
        } else status=L"Cannot save favorite";
    } else {
        auto now=inspect();
        if (menuAdapterId!=now.id || popup.current!=now.current) status=L"Adapter or DNS changed. Try again.";
        else if (id==dnsMenu::play) apply(profileIndex(profiles,favorite),false);
        else if (id==dnsMenu::restore) apply(0,false,true);
        else if (id>=dnsMenu::select) apply(id-dnsMenu::select,false);
    }
    refresh();
}

static void menu(HWND owner,POINT pt) {
    if (!tile) return;
    if (popup.window) { popup.close(); return; }
    refresh();
    auto a=inspect();
    menuOwner=owner;
    menuAdapterId=a.id;
    popup={};
    popup.items=profiles;
    popup.favorite=favorite;
    popup.theme=menuTheme;
    popup.autoMeasure=autoLatency;
    popup.interfaceIndex=a.index;
    popup.opacity=menuOpacity;
    popup.animations=animations;
    popup.adapter=a.name;
    popup.wifi=a.wifi;
    popup.current=a.current;
    popup.active=a.active;
    popup.busy=job.joinable();
    popup.action=menuAction;
    bool dark=appearance==L"dark" || (appearance!=L"light" && darkTheme());
    if (!popup.show(owner,pt,dark)) Wh_Log(L"Could not show DNS popup");
}

static void detach() {
    sequence.phase=switchMotion::Phase::idle;
    schedulePhase();
    pillHost=nullptr;
    stopMotion();
    if (pressMotion) { pressMotion.Stop(); pressMotion=nullptr; }
    popup.close();
    if (tile) {
        if (pressedToken) {
            tile.UnregisterPropertyChangedCallback(Primitives::ButtonBase::IsPressedProperty(),pressedToken);
            pressedToken=0;
        }
        tile.Click(left);
        tile.RightTapped(right);
    }
    uint32_t i = 0;
    if (tray && tile && tray.Children().IndexOf(tile,i)) tray.Children().RemoveAt(i);
    auto grid = tray ? tray.try_as<Grid>() : nullptr;
    if (grid && column && grid.ColumnDefinitions().IndexOf(column,i)) {
        grid.ColumnDefinitions().RemoveAt(i);
        for (auto element : grid.Children()) {
            auto child = element.try_as<FrameworkElement>();
            if (!child) continue;
            int c = Grid::GetColumn(child), span = Grid::GetColumnSpan(child);
            if (c > (int)i) Grid::SetColumn(child,c-1);
            else if (c < (int)i && c + span > (int)i) Grid::SetColumnSpan(child,span-1);
        }
    }
    column = nullptr;
    lastTip.clear();
    lastLabel.clear();
    tile = nullptr;
    tray = nullptr;
}

static uint32_t trayIndex(Panel const& panel) {
    auto grid = panel.try_as<Grid>();
    auto end = grid ? grid.ColumnDefinitions().Size() : panel.Children().Size();
    if (position == L"tray_right") return end;
    const bool after = position == L"tray_hidden_icons_right";
    auto name = after ? L"NotifyIconStack" :
        position == L"tray_before_omni_left" ? L"ControlCenterButton" :
        position == L"tray_before_clock" ? L"NotificationCenterButton" : nullptr;
    if (!name) return 0;
    auto child = FindChildByName(panel,name);
    uint32_t index = 0;
    while (child && !panel.Children().IndexOf(child,index))
        child = VisualTreeHelper::GetParent(child).try_as<FrameworkElement>();
    if (!child) return 0;
    if (grid) {
        index = Grid::GetColumn(child);
        if (after) index += Grid::GetColumnSpan(child);
    } else if (after) ++index;
    return index <= end ? index : 0;
}

static void update(HWND hwnd) {
    if (tile && tile.IsLoaded()) {
        static unsigned cycle;
        if (job.joinable() || lastTip.empty() || ++cycle % 5 == 0) refresh();
        return;
    }
    if (tile) detach();
    auto root = GetTaskbarXamlRoot(hwnd);
    if (!root) return;
    auto frame = FindChildByName(root.Content().try_as<FrameworkElement>(),L"SystemTrayFrameGrid");
    if (!frame) return;
    auto grid = frame.try_as<Grid>();
    if (!grid && !frame.try_as<StackPanel>()) return;
    tray = frame.as<Panel>();
    auto index = trayIndex(tray);
    pillHost=hwnd;
    tile = Button();
    tile.Name(L"WindhawkDnsSwitcher");
    tile.FontSize(fontSize);
    tile.MinHeight(0);
    tile.MaxHeight(32);
    tile.MinWidth(0);
    tile.Height(28);
    tile.Padding({0,0,0,0});
    tile.BorderThickness({0,0,0,0});
    tile.CornerRadius({14,14,14,14});
    tile.Background(SolidColorBrush(winrt::Windows::UI::Color{0,0,0,0}));
    tile.Margin({double(spacing),0,double(spacing),0});
    tile.VerticalAlignment(VerticalAlignment::Center);
    pressedToken=tile.RegisterPropertyChangedCallback(Primitives::ButtonBase::IsPressedProperty(),
        [](auto&&,auto&&) noexcept {
            try { if (tile && tile.IsPressed()) pressPill(); }
            catch (...) { Wh_Log(L"DNS press animation failed"); }
        });
    left = tile.Click([](auto&&,auto&&) noexcept {
        try { apply(profileIndex(profiles,favorite),true); } catch (...) { Wh_Log(L"Switch failed"); }
    });
    right = tile.RightTapped([hwnd](auto&&, Input::RightTappedRoutedEventArgs const& args) noexcept {
        try {
            args.Handled(true);
            POINT pt{};
            if (GetCursorPos(&pt)) PostMessageW(hwnd,showMenu,pt.x,pt.y);
        } catch (...) { Wh_Log(L"Could not show DNS menu"); }
    });
    if (grid) {
        column = ColumnDefinition();
        column.Width({1,GridUnitType::Auto});
        grid.ColumnDefinitions().InsertAt(index,column);
        for (auto element : grid.Children()) {
            auto child = element.try_as<FrameworkElement>();
            if (!child) continue;
            int c = Grid::GetColumn(child), span = Grid::GetColumnSpan(child);
            if (c >= (int)index) Grid::SetColumn(child,c+1);
            else if (c + span > (int)index) Grid::SetColumnSpan(child,span+1);
        }
        Grid::SetColumn(tile,index);
        tray.Children().Append(tile);
    } else tray.Children().InsertAt(index,tile);
    refresh();
}

static HANDLE stop;
static std::thread watcher;
static std::atomic<bool> reload{true};
static LRESULT CALLBACK subclass(HWND h, UINT msg, WPARAM w, LPARAM l, DWORD_PTR) {
    if (msg==WM_TIMER && w==phaseTimer && h==pillHost) {
        sequence.advance();
        schedulePhase();
        try { if (tile) refresh(); }
        catch (...) { Wh_Log(L"DNS switch animation update failed"); }
        return 0;
    }
    if (msg == showMenu) {
        try { if (!reload) menu(h,{LONG(w),LONG(l)}); }
        catch (...) { Wh_Log(L"Could not open DNS menu"); }
        return 0;
    }
    if (msg == tick || msg == WM_NCDESTROY) {
        try {
            if (msg == WM_NCDESTROY || w) detach();
            else {
                if (reload.exchange(false)) {
                    if (tile) detach();
                    load();
                    lastTip.clear();
                }
                update(h);
            }
        } catch (...) { Wh_Log(L"DNS taskbar update failed"); }
        if (msg == tick) return 0;
    }
    return DefSubclassProc(h,msg,w,l);
}

BOOL Wh_ModInit() {
    tick = RegisterWindowMessageW(L"Windhawk.DnsSwitcher.Refresh.v1");
    showMenu = RegisterWindowMessageW(L"Windhawk.DnsSwitcher.Menu.v1");
    if (!showMenu || !tick || !HookTaskbarDllSymbols()) return FALSE;
    stop = CreateEventW(nullptr,TRUE,FALSE,nullptr);
    return stop != nullptr;
}

void Wh_ModAfterInit() {
    watcher = std::thread([] {
        HWND attached = nullptr;
        do {
            HWND h = FindWindowW(L"Shell_TrayWnd",nullptr);
            DWORD pid = 0;
            if (h && GetWindowThreadProcessId(h,&pid) && pid == GetCurrentProcessId()) {
                if (h != attached && WindhawkUtils::SetWindowSubclassFromAnyThread(h,subclass,0))
                    attached = h;
                if (h == attached) SendMessageW(h,tick,0,0);
            } else attached = nullptr;
        } while (WaitForSingleObject(stop,2000) == WAIT_TIMEOUT);
        if (attached && IsWindow(attached)) {
            SendMessageW(attached,tick,1,0);
            WindhawkUtils::RemoveWindowSubclassFromAnyThread(attached,subclass);
        }
    });
}

void Wh_ModSettingsChanged() { reload = true; }

void Wh_ModBeforeUninit() {
    SetEvent(stop);
    if (watcher.joinable()) watcher.join();
    if (job.joinable()) job.join();
}

void Wh_ModUninit() { if (stop) CloseHandle(stop); }
#endif

