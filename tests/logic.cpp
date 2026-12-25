#define DNS_TEST
#include "../windhawk-dns-switcher.wh.cpp"
#include <cassert>

static dnsMenu::Menu sample;
static void simulate(int id,int dest) {
    if (id==dnsMenu::moreSettings) {
        MessageBoxW(nullptr,L"Opens Windhawk in the installed mod.",L"More settings",MB_OK);
        return;
    }
    if (id>=dnsMenu::star && id<dnsMenu::grip) {
        sample.favorite=sample.items.at(id-dnsMenu::star).ips;
        sample.scroll(0);
    } else if (id>=dnsMenu::grip) {
        auto order=dnsMenu::movedOrder(sample.items,id-dnsMenu::grip,dest);
        prioritize(sample.items,order);
        sample.scroll(0);
    } else {
        sample.current=id==dnsMenu::restore ? L"192.168.1.1" : id==dnsMenu::play ? sample.favorite : sample.items.at(id-dnsMenu::select).ips;
        sample.active=id!=dnsMenu::restore;
    }
}

static void preview(bool check,dnsMenu::Theme theme) {
    sample={};
    sample.theme=theme;
    sample.autoMeasure=false;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    sample.items={{L"Cloudflare",L"1.1.1.1"},{L"Google",L"8.8.8.8"},{L"Quad9",L"9.9.9.9"}};
    sample.current=L"1.1.1.1";
    sample.favorite=sample.current;
    sample.adapter=L"Wi-Fi";
    sample.active=true;
    sample.action=simulate;
    POINT pt{};
    GetCursorPos(&pt);
    HWND owner=CreateWindowExW(WS_EX_TOOLWINDOW,L"STATIC",L"DNS Preview",WS_POPUP,
        pt.x,pt.y,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    if (!owner) { assert(!check); return; }
    int stage=0;
    while (sample.show(owner,pt,true)) {
        if (check) {
            HWND h=sample.window;
            UpdateWindow(h);
            auto send=[&](UINT msg,int x,int y) {
                SendMessageW(h,msg,0,MAKELPARAM(sample.px(x),sample.px(y)));
            };
            if (stage==1 || stage==2) {
                int x=sample.tools+sample.button/2;
                assert(sample.hit(x,27)==(stage==1 ? dnsMenu::restore : dnsMenu::play));
                send(WM_LBUTTONDOWN,x,27);
                send(WM_LBUTTONUP,x,27);
                assert(!sample.window);
                if (stage==1) {
                    assert(sample.current==L"192.168.1.1" && !sample.active);
                    stage=2;
                    continue;
                }
                assert(sample.current==sample.favorite && sample.active);
                stage=3;
                break;
            }
            send(WM_LBUTTONDOWN,sample.width-58,sample.top+sample.row+20);
            send(WM_LBUTTONUP,sample.width-58,sample.top+sample.row+20);
            assert(sample.items[0].name==L"Cloudflare" && sample.favorite==L"8.8.8.8");
            send(WM_LBUTTONDOWN,sample.width-24,sample.top+20);
            send(WM_MOUSEMOVE,sample.width-24,sample.top+2*sample.row+20);
            send(WM_LBUTTONUP,sample.width-24,sample.top+2*sample.row+20);
            assert(sample.items[2].name==L"Cloudflare" && profileIndex(sample.items,sample.favorite)==0);
            assert(sample.current==L"1.1.1.1");
            send(WM_LBUTTONDOWN,60,sample.top+sample.row+20);
            send(WM_LBUTTONUP,60,sample.top+sample.row+20);
            assert(!sample.window && sample.current==L"9.9.9.9" && sample.current!=sample.favorite);
            stage=1;
            continue;
        }
        MSG msg{};
        auto previous=sample.current;
        while (sample.window && GetMessageW(&msg,nullptr,0,0)>0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (previous==sample.current) break;
    }
    if (check) assert(stage==3);
    DestroyWindow(owner);
}

// Exercise the async socket path with a loopback-only DNS responder.
static void latencyCheck() {
    WSADATA ws{};
    assert(WSAStartup(MAKEWORD(2,2),&ws)==0);
    SOCKET server=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    sockaddr_in local{};
    local.sin_family=AF_INET;
    local.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    int len=sizeof(local);
    assert(bind(server,(sockaddr*)&local,len)==0);
    assert(getsockname(server,(sockaddr*)&local,&len)==0);
    DWORD timeout=1000;
    setsockopt(server,SOL_SOCKET,SO_RCVTIMEO,(char*)&timeout,sizeof(timeout));
    dnsMenu::Menu m;
    m.adapter=L"Loopback";
    m.queryPort=ntohs(local.sin_port);
    m.items={{L"A",L"127.0.0.1"},{L"B",L"127.0.0.1,127.0.0.2"}};
    m.window=CreateWindowExW(0,L"STATIC",L"",WS_POPUP,0,0,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(m.window && SetWindowSubclass(m.window,m.proc,1,reinterpret_cast<DWORD_PTR>(&m)));
    m.invoke(m.hit(m.tools+m.button+17,27));
    assert(m.window);
    assert(m.measuring() && m.probes.size()==1 && !m.hit(m.tools+m.button+17,27));
    sockaddr_in peer{};
    unsigned char data[512]{};
    int n=recvfrom(server,(char*)data,sizeof(data),0,(sockaddr*)&peer,&len);
    assert(n==sizeof(m.question));
    data[2]=0x81; data[3]=0x80; data[7]=1;
    assert(!m.matches(data,n,m.probes[0].id^1));
    unsigned char answer[]={0xc0,12,0,1,0,1,0,0,0,1,0,4,127,0,0,1};
    memcpy(data+n,answer,sizeof(answer));
    n+=sizeof(answer);
    assert(sendto(server,(char*)data,n,0,(sockaddr*)&peer,len)==n);
    MSG msg{};
    for (int i=0;i<100 && m.measuring();++i) {
        while (PeekMessageW(&msg,m.window,0,0,PM_REMOVE)) DispatchMessageW(&msg);
        Sleep(5);
    }
    assert(!m.measuring() && m.probes.front().value.ends_with(L"ms"));
    m.invoke(m.hit(m.tools+m.button+17,27));
    assert(m.window);
    m.probes.front().sent-=std::chrono::seconds(3);
    m.expire();
    assert(!m.measuring() && m.probes.front().value==L"Timeout");
    m.invoke(m.hit(m.tools+m.button+17,27));
    assert(m.window);
    m.close();
    assert(!m.winsock && !m.measuring());
    closesocket(server);
    WSACleanup();
}

int main(int argc, char** argv) {
    switchMotion::State seq;
    for (bool restoring : {false,true}) {
        seq.begin(restoring,restoring,true);
        assert(seq.from==restoring && seq.target!=restoring);
        assert(seq.phase==switchMotion::Phase::slide && seq.delay()==370);
        seq.advance();
        assert(seq.phase==switchMotion::Phase::amber && seq.delay()==210);
        seq.advance();
        assert(seq.phase==switchMotion::Phase::idle && !seq.delay());
    }
    seq.begin(true,false,true);
    assert(seq.target && seq.phase==switchMotion::Phase::amber);
    seq.begin(false,false,false);
    assert(seq.target && !seq.delay());
    vector<Profile> native;
    assert(addNamedProfile(native,L"Cloudflare",L"1.1.1.1, 1.0.0.1"));
    assert(native[0].name==L"Cloudflare" && native[0].ips==L"1.1.1.1,1.0.0.1");
    assert(addNamedProfile(native,L"DNS, Lab",L" 9.9.9.9 "));
    assert(native[1].name==L"DNS, Lab" && native[1].ips==L"9.9.9.9");
    assert(!addNamedProfile(native,L"",L"9.9.9.9"));
    assert(!addNamedProfile(native,L"Bad",L"1.1.1.1, 1.1.1.1"));
    assert(!addNamedProfile(native,L"Bad",L"1.1.1.1, 1.0.0.1, 9.9.9.9"));
    assert(!addNamedProfile(native,L"Bad",L"1.1.1.256"));
    vector<Profile> rows;
    assert(addProfileRow(rows,L"Cloudflare, 1.1.1.1, 1.0.0.1"));
    assert(rows[0].name==L"Cloudflare" && rows[0].ips==L"1.1.1.1,1.0.0.1");
    assert(addProfileRow(rows,L"  Google  ,  8.8.8.8 "));
    assert(rows[1].name==L"Google" && rows[1].ips==L"8.8.8.8");
    assert(addProfileRow(rows,L"Google,8.8.8.8") && rows.size()==2);
    assert(!addProfileRow(rows,L"bad,1.2.3.4,5.6.7.8,9.9.9.9"));
    assert(!addProfileRow(rows,L"bad,1.2.3.4,1.2.3.4"));
    assert(!addProfileRow(rows,L"bad,1.2.3.4 5.6.7.8"));
    assert(!addProfileRow(rows,L"bad,9.9.9.999"));
    assert(!addProfileRow(rows,L",9.9.9.9"));
    assert(!addProfileRow(rows,L"bad"));
    assert(addProfile(rows,L"Legacy",L"9.9.9.9",L"") && rows.size()==3);
    if (argc == 2 && (std::string(argv[1]) == "--preview" || std::string(argv[1]) == "--smoke")) {
        bool check=std::string(argv[1])=="--smoke";
        preview(check,dnsMenu::Theme::Normal);
        if (check) {
            preview(true,dnsMenu::Theme::Transparent);
            preview(true,dnsMenu::Theme::Frosted);
            preview(true,dnsMenu::Theme::Acrylic);
            preview(true,dnsMenu::Theme::Mica);
            preview(true,dnsMenu::Theme::MicaAlt);
        }
        return 0;
    }
    latencyCheck();
    assert(normalize(L"") == L"");
    assert(normalize(L"10.1.2.3  10.1.2.4") == L"10.1.2.3,10.1.2.4");
    assert(!normalize(L"1.1.1.1';exit"));
    assert(!normalize(L"1.1.1.256"));
    assert(!normalize(L"::1"));
    assert(!normalize(L"0.0.0.0"));
    vector<Profile> p{{L"A",L"a"},{L"B",L"b"},{L"C",L"c"}};
    prioritize(p,L"removed|c|c|a|");
    assert(p[0].name == L"C" && p[1].name == L"A" && p[2].name == L"B");
    // Cancelling the first switch leaves no record. Cancelling a subsequent
    // switch keeps the original adapter mode and the last applied profile.
    assert(confirmedRecord(false,L"",L"").empty());
    assert(confirmedRecord(false,L"",L"9.9.9.9").empty());
    assert(confirmedRecord(true,L"",L"1.1.1.1")==L"|1.1.1.1|");
    assert(confirmedRecord(true,L"8.8.8.8",L"1.1.1.1")==L"8.8.8.8|1.1.1.1|");
    assert(!managed(L"9.9.9.9",L"1.1.1.1",L""));
    assert(managed(L"a",L"a",L"b"));
    assert(managed(L"b",L"a",L"b"));
    assert(!managed(L"external",L"a",L"b"));
    assert(!managed(L"",L"",L""));
    using namespace dnsMenu;
    constexpr int top=Menu::top, row=Menu::row;
    Menu m;
    assert(m.theme==Theme::Normal && m.opacity==55);
    assert(parseTheme(L"")==Theme::Normal && parseTheme(L"unknown")==Theme::Normal);
    assert(parseTheme(L"normal")==Theme::Normal);
    assert(parseTheme(L"transparent")==Theme::Transparent);
    assert(parseTheme(L"mica")==Theme::Mica);
    assert(parseTheme(L"micaAlt")==Theme::MicaAlt);
    assert(parseTheme(L"acrylic")==Theme::Acrylic);
    assert(parseTheme(L"frosted")==Theme::Frosted);
    for (bool dark : {true,false}) {
        m.dark=dark;
        DWORD material[]={m.surface(),m.rim(),m.raised(),m.selection(),0x123456};
        m.prepareMaterial(material,5);
        assert(!material[0] && !material[1] && material[4]==0xff123456);
        assert((material[2]>>24)==22 && (material[3]>>24)==40);
        for (int opacity : {25,55,72,100}) {
            m.opacity=opacity;
            vector<DWORD> pixels(40*40,m.surface());
            pixels[801]=0x123456;
            pixels[802]=m.raised();
            pixels[803]=m.selection();
            pixels[804]=m.rim();
            m.preparePixels(pixels.data(),40,40);
            assert(pixels[0]==0 && pixels.back()==0);
            assert(pixels[801]==0xff123456);
            for (int i : {802,803,804,820}) {
                DWORD c=pixels[i];
                assert(GetRValue(c)==GetGValue(c) && GetGValue(c)==GetBValue(c));
                if (i!=804) assert((c>>24)==MulDiv(opacity,255,100));
            }
            assert((pixels[820]>>24)==MulDiv(opacity,255,100));
        }
    }
    m.items=p;
    m.adapter=L"Wi-Fi";
    m.active=true;
    assert(m.hit(m.tools+m.button+17,27)==refreshLatency);
    assert(m.hit(55,top+10)==dnsMenu::select);
    assert(m.hit(m.width-58,top+row+10)==star+1);
    assert(m.hit(m.width-24,top+2*row+10)==grip+2);
    assert(m.hit(m.tools+17,27)==restore);
    assert(m.hit(m.tools+2*m.button+17,27)==moreSettings);
    assert(m.hit(55,top-1)==0);
    assert(m.hit(55,m.bottom()+2)==0);
    m.active=false;
    m.favorite=p.back().ips;
    assert(m.hit(m.tools+17,27)==play);
    m.current=m.favorite;
    assert(m.hit(m.tools+17,27)==0);
    m.current=L"";
    m.active=true;
    assert(m.hit(m.tools+17,27)==restore);
    m.busy=true;
    assert(m.command(0)==0 && m.command(2)==moreSettings);
    assert(managed(L"",tracked(L""),L""));
    assert(managed(L"",L"1.1.1.1",tracked(L"")));
    assert(!managed(L"",L"1.1.1.1",L""));
    assert(profileIndex(p,L"missing")==p.size());
    m.busy=true;
    assert(m.hit(55,top+10)==0 && m.hit(m.tools+17,27)==0);
    m.busy=false;
    m.adapter.clear();
    assert(m.hit(55,top+10)==0 && m.hit(m.tools+2*m.button+17,27)==moreSettings);
    assert(movedOrder(p,0,2)==L"a|b|c|");
    assert(movedOrder(p,2,0)==L"b|c|a|");
    assert(movedOrder(p,-1,0).empty());
    for (int i=3;i<32;++i) m.items.push_back({L"Server",L"10.0.0.1"});
    m.visible=7;
    m.offset=25;
    assert(m.hit(55,top+row*6+10)==0);
    m.adapter=L"LAN";
    assert(m.hit(55,top+row*6+10)==dnsMenu::select+31);
}
