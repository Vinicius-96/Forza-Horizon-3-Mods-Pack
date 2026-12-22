// Executar na raiz do Azimuth. Não inicia a plataforma nem grava overrides.
// 1.26.0: os arquivos vêm do jogo (src/gerador): primeiro confere o que cada apply_* entrega, depois o grid como antes.
#define FH3MOD_PLATFORM_VERSION "1.4.2"
#include "../src/desbloqueio_menus.cpp"
#include <cassert>
#include <map>
static int delivered, cleared;
static bool fail_pvs;
static std::map<std::string, size_t> g_set, g_cleared;   // fase 1: o que os apply_* entregaram / limparam
static bool g_phase1 = true;
int main() {
    wchar_t root[MAX_PATH]{};
    auto length=GetCurrentDirectoryW(MAX_PATH,root);
    assert(length>0 && length<MAX_PATH);
    FH3ModApi api{};
    api.azimuth_dir=root;
    api.api_version=17;
    api.playing_online=[](){return 0;};
    api.log=[](FH3Mod*,const char* s){ std::printf("  log: %s\n", s); };
    api.add_sql=[](FH3Mod*,const char*){};
    api.set_file=[](FH3Mod*,const char* path,const void* data,size_t size) {
        assert(data);
        if (g_phase1 && !std::strstr(path,"ribbon_00")) { g_set[path]=size; return 1; }
        bool pvs=std::strstr(path,"Australia_00.pvs")!=nullptr;
        assert(size==(pvs?32655469u:277431u));
        if (pvs) {
            const unsigned* h=reinterpret_cast<const unsigned*>(static_cast<const char*>(data)+16);
            assert(h[0]==71305 && h[1]==131028);
        }
        ++delivered;
        return (pvs&&fail_pvs)?0:1;
    };
    api.clear_file=[](FH3Mod*,const char* path){ if (g_phase1) { g_cleared[path]=1; return; } ++cleared; };
    g_api=&api;
    g_mod=reinterpret_cast<FH3Mod*>(1);
    g_ini=std::wstring(root)+L"\\fh3-mods\\DesbloqueioMenus.ini";
    {   // fase 1: dados montados a partir do jogo e entregues pelos apply_*, com todas as opções ligadas
        g_media=std::wstring(root)+L"\\Forza Horizon 3 Opus_1.0.125.0_x64\\Opus_1.0.125.0_x64__8wekyb3d8bbwe\\Mount\\media";
        gerador::montar_dados(g_media,g_dados,[](const std::string& s){ std::printf("  gerador: %s\n",s.c_str()); assert(false); });
        assert(g_dados.vagas_ok && g_dados.perfis_ok && g_dados.anna_ok && g_dados.golias_ok);
        g_goliath=g_goliath_asphalt=g_minimap=g_minimap_full=g_minimap_tilt=g_sharp_map=g_relief_map=true;
        apply_goliath(); apply_goliath_asphalt(); apply_minimap(); apply_minimap_layout(); apply_map_tiles();
        const std::pair<const char*,size_t> want[]={
            {"EntityModel/Entities/Australia/byron_bay_campaign_slots.xml",1815},
            {"openworld/australia/aitracks/Route2501.owt",1091584},{"openworld/australia/aitracks/Route2501.nav",155024},
            {"UI/MapProfiles/MapProfileHud.xml",5942},{"UI/MapProfiles/MapProfileHudMountain.xml",5996},
            {"UI/MapProfiles/MapProfileHudOpusIsland.xml",6013},{"UI/Controls/HUDAnnaControl.xaml",43074},
            {"ui/textures/Anthem/HUD/ANNA_Glow_On.swatchbin",102487},
            {"ui/textures/data_bound/Map_Australia/1-0-0.swatchbin",1402967},{"ui/textures/data_bound/Map_Australia/3-7-7.swatchbin",5597271}};
        for (auto& w : want) {
            auto it=g_set.find(w.first);
            std::printf("  %-62s %s\n", w.first, it==g_set.end() ? "NÃO ENTREGUE" : it->second==w.second ? "ok" : "TAMANHO ERRADO");
            assert(it!=g_set.end() && it->second==w.second);
        }
        assert(g_set.size()==7+5+68 && g_cleared.empty());
        // desligando: tudo volta ao do jogo
        g_goliath=g_goliath_asphalt=g_minimap=g_minimap_full=g_minimap_tilt=g_sharp_map=g_relief_map=false;
        g_set.clear();
        apply_goliath(); apply_goliath_asphalt(); apply_minimap(); apply_minimap_layout(); apply_map_tiles();
        assert(g_set.empty() && g_cleared.size()==1+2+3+1+5+68);
        // sem os dados (pasta media errada): nada é entregue, tudo limpo
        g_dados=gerador::Dados{}; g_cleared.clear();
        g_goliath=g_goliath_asphalt=g_minimap=g_minimap_full=g_minimap_tilt=true;
        apply_goliath(); apply_goliath_asphalt(); apply_minimap(); apply_minimap_layout();
        assert(g_set.empty());
        std::puts("OK: dados do jogo entregues pelos apply_* (80 arquivos), desligar limpa tudo, sem dados nada é entregue");
        g_phase1=false; g_goliath_asphalt=true;
    }
    g_grid_ready=apply_grid();
    assert(g_grid_ready && delivered==2 && !cleared);
    FH3Context ctx{};
    alignas(8) int stack[16]{};
    ctx.rsp=reinterpret_cast<uint64_t>(stack);
    ctx.rax=1; ctx.rdx=2;
    stack[12]=2500;
    gantry_prefix_hook(&ctx,nullptr);
    assert(ctx.rdx==2);
    stack[12]=2501;
    gantry_prefix_hook(&ctx,nullptr);
    assert(ctx.rdx==1);
    std::vector<uint8_t> world(0x1ef00), records(gridEnd*0x70);
    std::vector<unsigned> reverse(gridEnd);
    std::vector<uint64_t> rows(12);
    ctx.rbp=uintptr_t(world.data());
    ctx.r13=ctx.rbp+0xf648;
    auto q=ctx.r13;
    grid_field<uintptr_t>(ctx.rbp+0xfb40)=uintptr_t(records.data());
    grid_field<uintptr_t>(ctx.rbp+0xfb48)=uintptr_t(records.data()+records.size());
    grid_field<uintptr_t>(q)=uintptr_t(rows.data());
    grid_field<uintptr_t>(q+0x18)=uintptr_t(reverse.data());
    grid_field<unsigned>(q+0x30)=12;
    grid_field<unsigned>(q+0x34)=gridEnd;
    auto& count=grid_field<unsigned>(q+0x38);
    count=6;
    for(unsigned i=0;i<6;i++){
        auto dst=uintptr_t(records.data())+(gridFirst+i)*0x70;
        grid_field<unsigned>(uintptr_t(records.data())+gridSources[i]*0x70+0x60)=gridModels[i];
        grid_field<unsigned>(dst+0x60)=gridModels[i];
        grid_field<int>(dst+0x64)=-1;
        grid_field<uintptr_t>(dst+0x68)=1;
        reverse[gridSources[i]]=i+1;
        rows[i]=(uint64_t(gridSources[i])<<32)|(i%2 ? 0xf1 : 0x10);
    }
    grid_field<unsigned>(q+0x30)=11;
    grid_stream_hook(&ctx,nullptr);
    assert(count==6 && !reverse[gridFirst]);
    grid_field<unsigned>(q+0x30)=12;
    reverse[gridSources[5]]=7;
    grid_stream_hook(&ctx,nullptr);
    assert(count==6 && !reverse[gridFirst]);
    reverse[gridSources[5]]=6;
    grid_field<uintptr_t>(ctx.rbp+0xfb48)-=6*0x70;
    grid_stream_hook(&ctx,nullptr);
    assert(count==6);
    grid_field<uintptr_t>(ctx.rbp+0xfb48)+=6*0x70;
    grid_stream_hook(&ctx,nullptr);
    grid_stream_hook(&ctx,nullptr);
    assert(count==12 && !gridFault);
    for(unsigned i=0;i<6;i++){
        assert(reverse[gridFirst+i]==i+7);
        assert((rows[6+i]>>32)==gridFirst+i && uint8_t(rows[6+i])==uint8_t(rows[i]));
        assert(reverse[gridSources[i]]==i+1 && (rows[i]>>32)==gridSources[i]);
    }
    std::puts("OK: seis entradas, carga/descarga, duplicatas, capacidade, indice invalido e PVS original");
    std::vector<uintptr_t> instances(2*gridEnd);
    alignas(16) uint8_t obj[0xa0]{};
    grid_field<uintptr_t>(ctx.rbp+0x1eea8)=uintptr_t(instances.data());
    instances[2*(gridEnd-1)]=uintptr_t(obj);
    obj[0x9c]=1;
    auto status=grid_status(ctx.rbp,true);
    assert(status.present==32 && status.enabled==32 && status.bounds==32 && !status.model);
    assert(!grid_status(ctx.rbp,false).present);
    obj[0]=1;
    obj[0x9c]=0;
    status=grid_status(ctx.rbp,true);
    assert(!status.bounds && !status.enabled && status.present==32);
    {   // peças visuais: arquivos originais (tools/amostras_grid), na ordem de kGridPieces
        const wchar_t* files[]={L"36817",L"8381",L"8186",L"12473",L"8187",L"8419",L"8188",L"63498",L"8189",L"12462"};
        auto point=[](const std::vector<uint8_t>& d, size_t p, size_t box, float (&v)[3]) {
            for (int j=0;j<3;j++) {
                uint16_t q; float a,b;
                std::memcpy(&q,&d[p+2*j],2); std::memcpy(&a,&d[box+4*j],4); std::memcpy(&b,&d[box+16+4*j],4);
                v[j]=a+(b-a)*q/65535.f;
            }
        };
        for (unsigned i=0;i<kNewPieces;i++) {
            std::wstring path=std::wstring(root)+L"\\FH3-DesbloqueioMenus\\tools\\amostras_grid\\p"+files[i]+L".bin";
            FILE* f=_wfopen(path.c_str(),L"rb"); assert(f);
            std::vector<uint8_t> a(65536); a.resize(std::fread(a.data(),1,a.size(),f)); std::fclose(f);
            auto b=a, cut=a;
            unsigned n; std::memcpy(&n,a.data(),4);
            const size_t box=4+n+8;
            assert(!move_grid_piece(cut.data(),cut.size()/2,i));             // cortado ao meio: recusa sem escrever
            assert(!move_grid_piece(cut.data(),cut.size(),i==9?0:9) && cut==a);   // peca trocada: idem
            assert(move_grid_piece(b.data(),b.size(),i));
            auto again=b; assert(!move_grid_piece(again.data(),again.size(),i) && again==b);
            float worst=0, nearest=1e9f, angle=0, first[3]{}; unsigned seen=0;
            const auto& m=kGridMove[kGridPieces[i].gate];
            for (size_t p=box+32;p+32<=a.size();p++) {
                const uint8_t mark[]={0,0,0x80,0x80};
                if (std::memcmp(&a[p+8],mark,4) || std::memcmp(&a[p+28],"\xff\xff\xff\xff",4)) continue;
                float o[3], w[3], r[3]; point(a,p,box,o); point(b,p,box,w); grid_rotate(m,o,r);
                const float fall=kGridDrop[grid_first_drop(i)+seen]*.01f; r[1]+=fall;
                const float side=(w[0]-4282.852f)*-.907895f+(w[2]+4696.679f)*.419198f;
                assert(side>5 && !kGridPieces[i].gate ? fall<-.4f && fall>-2.9f : fall==0);   // so o lado direito desce
                float e=0; for(int j=0;j<3;j++) e+=std::pow(r[j]+m[3][j]-w[j],2.f);
                worst=std::fmax(worst,std::sqrt(e));
                nearest=std::fmin(nearest,std::hypot(w[0]-4282.852f,w[2]+4696.679f));
                for (int k=0;k<2;k++) {
                    unsigned x,y; std::memcpy(&x,&a[p+12+4*k],4); std::memcpy(&y,&b[p+12+4*k],4);
                    float s[3],t[3],u[3]; for(int j=0;j<3;j++){s[j]=(x>>10*j&1023)/1023.f*2-1;t[j]=(y>>10*j&1023)/1023.f*2-1;}
                    grid_rotate(m,s,u); for(int j=0;j<3;j++) angle=std::fmax(angle,std::fabs(u[j]-t[j]));
                }
                assert(!std::memcmp(&a[p+6],&b[p+6],6) && !std::memcmp(&a[p+20],&b[p+20],12));
                if (!seen++) std::memcpy(first,w,sizeof first);
                p+=31;
            }
            assert(seen==kGridPieces[i].instances && worst<.02f && angle<.003f);
            std::printf("  peca %u: %u objetos, erro %.4f m, primeiro (%.2f %.2f %.2f), mais perto da largada %.1f m\n",
                kGridPieces[i].id,seen,worst,first[0],first[1],first[2],nearest);
            if (kGridPieces[i].gate) assert(std::hypot(first[0]-4282.852f,first[1]-156.21f,first[2]+4696.679f)<.05f);
        }
        // zona: só cresce se enxergar a largada; conteúdo anterior preservado; não repete
        static std::vector<uint64_t> req, vis;
        alignas(8) uint8_t zone[0xc0]{}; const auto z=uintptr_t(zone);
        auto bind=[](uintptr_t v, std::vector<uint64_t>& d){ grid_field<uintptr_t>(v)=uintptr_t(d.data());
            grid_field<uintptr_t>(v+8)=uintptr_t(d.data()+d.size()); };
        GridResize growReq=[](uintptr_t v,size_t n){ req.resize(n); grid_field<uintptr_t>(v)=uintptr_t(req.data()); grid_field<uintptr_t>(v+8)=uintptr_t(req.data()+n); };
        GridResize growVis=[](uintptr_t v,size_t n){ vis.resize(n); grid_field<uintptr_t>(v)=uintptr_t(vis.data()); grid_field<uintptr_t>(v+8)=uintptr_t(vis.data()+n); };
        assert(!extend_grid_zone(z,growReq,growVis));                        // zona vazia
        req={7,8,9}; vis={100,200}; bind(z+0x48,req); bind(z+0x78,vis);
        assert(!extend_grid_zone(z,growReq,growVis) && vis.size()==2);
        vis={100,29759,200}; bind(z+0x78,vis);
        assert(extend_grid_zone(z,growReq,growVis) && vis.size()==13 && req.size()==13 && vis[1]==29759 && req[2]==9);
        assert(vis[3]==(0xffffffff00000000ull|71295) && req[12]==((uint64_t(71304)<<32)|131027));
        assert(!extend_grid_zone(z,growReq,growVis) && vis.size()==13);
        FH3Context c{};
        c.rbx=71304; grid_lookup_hook(&c,nullptr); assert(c.rbx==30094);
        c.rbx=71305; grid_lookup_hook(&c,nullptr); assert(c.rbx==71305);
        c.rbx=71294; grid_lookup_hook(&c,nullptr); assert(c.rbx==71294);
        std::puts("OK: dez pecas visuais movidas, zonas e redirecionamento");
    }
    fail_pvs=true;
    assert(!apply_grid() && delivered==4 && cleared==2);
    api.playing_online=[](){return 1;};
    assert(!apply_grid() && delivered==4 && cleared==4);
    std::puts("OK: hashes, entrega simulada, prefixos, falha parcial, bloqueio online");
}
