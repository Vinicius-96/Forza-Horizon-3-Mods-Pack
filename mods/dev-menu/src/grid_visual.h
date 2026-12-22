// 1.16.0: parte VISUAL do grid da Golias original na largada da Golias (Asfalto).
//
// Conferido em game_copy.exe 1.0.125.0 e nos GeoChunks (só leitura):
// - As peças do cenário são arquivos "procedurais" (tipo 0) dentro dos GeoChunks: nome, tipo, versão, caixa (8 floats),
//   biblioteca, float, lista de rotas, chave e blocos de instâncias de 32 bytes: posição u16x3 relativa à caixa, escala,
//   e dois vetores 10:10:10 (eixo X e vertical). gerente+1EEE8 tem uma vaga por peça (total no PVS+4, gerente+FAC4).
// - Cada zona (PVSZ, lida em 1E5A093) pede recursos em +48 (pares vaga, tipo<<24|id; vagas até PVS+10, gerente+FAD0) e
//   lista as peças visíveis em +78 (pares id, máscara). O carregador resolve a etiqueta em 1E042C0 e o conteúdo é
//   interpretado em 23454E8, com o id em job+118 e os bytes em job+130..138.
// Aqui: dez ids novos usam o conteúdo das peças originais, movido só na cópia em memória. Nada do original muda.
#pragma once

constexpr unsigned kPieces=71295, kSlots=131018;      // totais do PVS original (arquivo +16 e +20)
struct GridPiece { unsigned id, instances; bool gate; };
constexpr GridPiece kGridPieces[]={
    {32251,114,false},{32252,1,false},{32253,16,false},{32254,4,false},{32255,4,false},
    {32256,24,false},{32257,24,false},{43746,132,false},{43747,132,false},{30094,1,true}};
constexpr unsigned kNewPieces=sizeof kGridPieces/sizeof *kGridPieces;
#include "grid_altura.h"
constexpr unsigned grid_first_drop(unsigned piece) {
    unsigned n=0;
    for (unsigned i=0;i<piece;i++) n+=kGridPieces[i].instances;
    return n;
}
static_assert(sizeof kGridDrop/sizeof *kGridDrop==grid_first_drop(kNewPieces));
// Peças já existentes ao lado da largada no asfalto: radares 38 (4262,-4720 e 4277,-4727) e o pórtico da 2382.
// Uma zona que enxerga uma delas enxerga a largada.
constexpr unsigned kGridMarkers[]={29758,29759,30064};
// Mesmas matrizes das cópias de colisão (grid_asfalto.pl), linha = eixo, última = translação.
constexpr float kGridMove[2][4][3]={
    {{0.83187211f,-0.0055124275f,-0.55493999f},{-0.014888587f,0.99936908f,-0.032245558f},
     {0.55476761f,0.035086453f,0.83126521f},{2985.3059f,230.50545f,1372.9072f}},
    {{0.83183104f,0,-0.55502892f},{0,1,0},{0.55502892f,0,0.83183104f},{2985.0986f,54.060001f,1372.4579f}}};

inline void grid_rotate(const float (&m)[4][3], const float (&v)[3], float (&out)[3]) {
    for (int j=0;j<3;j++) out[j]=v[0]*m[0][j]+v[1]*m[1][j]+v[2]*m[2][j];
}
inline uint32_t grid_turn(const float (&m)[4][3], uint32_t packed) {
    float v[3], r[3];
    for (int j=0;j<3;j++) v[j]=float(packed>>(10*j)&1023)/1023.f*2-1;
    grid_rotate(m,v,r);
    uint32_t out=packed&0xc0000000u;
    for (int j=0;j<3;j++) {
        float q=std::floor((r[j]+1)*.5f*1023+.49f);
        out|=uint32_t(q<0?0:q>1023?1023:q)<<(10*j);
    }
    return out;
}

// Move uma peça inteira sem mudar o tamanho dos dados. Só escreve depois de validar tudo.
inline bool move_grid_piece(uint8_t* data, size_t size, unsigned piece) {
    if (!data || piece>=kNewPieces || size<64 || size>65536) return false;
    const auto& info=kGridPieces[piece];
    const auto& m=kGridMove[info.gate];
    size_t at=0;
    auto text=[&](size_t& pos, uint32_t& len) {
        if (at+4>size) return false;
        std::memcpy(&len,data+at,4);
        pos=at+4;
        if (len>200 || pos+len+4>size) return false;
        at=pos+len;
        return true;
    };
    size_t name,lib,routes,key; uint32_t nName,nLib,nRoutes,nKey, version;
    if (!text(name,nName) || nName<20 || std::memcmp(data+name,"australia_procedural",20)) return false;
    at+=4;                                  // tipo
    if (at+36>size) return false;
    std::memcpy(&version,data+at,4);
    const size_t box=at+4;
    at=box+32;
    if (version!=6 || !text(lib,nLib)) return false;
    at+=4;
    if (!text(routes,nRoutes) || !text(key,nKey)) return false;
    const char* wantRoutes=info.gate?"2500":"1371;2383;2500";
    const char* wantKey=info.gate?"FINISH_LINE_2500":"";
    if (nRoutes!=std::strlen(wantRoutes) || std::memcmp(data+routes,wantRoutes,nRoutes) ||
        nKey!=std::strlen(wantKey) || std::memcmp(data+key,wantKey,nKey)) return false;
    float old[8], lo[3], hi[3];
    std::memcpy(old,data+box,sizeof old);
    for (int j=0;j<3;j++) if (!(old[j+4]>old[j])) return false;
    for (int c=0;c<8;c++) {
        float v[3], r[3];
        for (int j=0;j<3;j++) v[j]=old[j+((c>>j&1)?4:0)];
        grid_rotate(m,v,r);
        for (int j=0;j<3;j++) {
            r[j]+=m[3][j];
            if (!c || r[j]<lo[j]) lo[j]=r[j];
            if (!c || r[j]>hi[j]) hi[j]=r[j];
        }
    }
    // Assenta no terreno do asfalto (cm por objeto); a caixa desce junto para caber o mais baixo.
    const short* drop=kGridDrop+grid_first_drop(piece);
    short lowest=0;
    for (unsigned i=0;i<info.instances;i++) if (drop[i]<lowest) lowest=drop[i];
    lo[1]+=lowest*.01f;
    auto scan=[&](bool write) {
        unsigned found=0;
        const uint8_t mark[]={0,0,0x80,0x80}, end[]={255,255,255,255};
        for (size_t p=at;p+32<=size;) {
            if (std::memcmp(data+p+8,mark,4) || std::memcmp(data+p+28,end,4)) { ++p; continue; }
            ++found;
            if (write) {
                uint16_t q[3]; uint32_t axis[2]; float v[3], r[3];
                std::memcpy(q,data+p,6);
                std::memcpy(axis,data+p+12,8);
                for (int j=0;j<3;j++) v[j]=old[j]+(old[j+4]-old[j])*q[j]/65535.f;
                grid_rotate(m,v,r);
                r[1]+=drop[found-1]*.01f;
                for (int j=0;j<3;j++) {
                    float t=(r[j]+m[3][j]-lo[j])/(hi[j]-lo[j])*65535.f+.5f;
                    q[j]=uint16_t(t<0?0:t>65535?65535:t);
                }
                for (auto& a:axis) a=grid_turn(m,a);
                std::memcpy(data+p,q,6);
                std::memcpy(data+p+12,axis,8);
            }
            p+=32;
        }
        return found;
    };
    if (scan(false)!=info.instances) return false;
    scan(true);
    for (int j=0;j<3;j++) { old[j]=lo[j]; old[j+4]=hi[j]; }
    std::memcpy(data+box,old,sizeof old);
    data[name]='A';                         // nome próprio, sem repetir o da peça original
    std::memcpy(data+routes,info.gate?"2501":"2501;2501;2501",nRoutes);
    if (nKey) data[key+nKey-1]='1';
    return true;
}

using GridResize=void(*)(uintptr_t, size_t);
template<class T> T& grid_field(uintptr_t at);
// Acrescenta as peças novas às duas listas da zona. Retorna 1 se acrescentou, 0 se a zona não enxerga a largada.
inline int extend_grid_zone(uintptr_t zone, GridResize resizeRequests, GridResize resizeVisible) {
    auto first=grid_field<uintptr_t>(zone+0x78), end=grid_field<uintptr_t>(zone+0x80);
    const auto r0=grid_field<uintptr_t>(zone+0x48), r1=grid_field<uintptr_t>(zone+0x50);
    if (!first || end<=first || (end-first)%8 || end-first>8*20000 ||
        !r0 || r1<=r0 || (r1-r0)%8 || r1-r0>8*20000) return 0;
    bool sees=false;
    for (auto p=first;p<end;p+=8) {
        const unsigned id=grid_field<unsigned>(p);
        if (id>=kPieces) return 0;
        for (unsigned marker:kGridMarkers) sees|=id==marker;
    }
    if (!sees) return 0;
    const size_t visible=(end-first)/8, requests=(r1-r0)/8;
    resizeVisible(zone+0x78,visible+kNewPieces);
    resizeRequests(zone+0x48,requests+kNewPieces);
    const auto v=grid_field<uintptr_t>(zone+0x78)+8*visible, r=grid_field<uintptr_t>(zone+0x48)+8*requests;
    for (unsigned i=0;i<kNewPieces;i++) {
        grid_field<unsigned>(v+8*i)=kPieces+i;
        grid_field<unsigned>(v+8*i+4)=0xffffffffu;
        grid_field<unsigned>(r+8*i)=kSlots+i;
        grid_field<unsigned>(r+8*i+4)=kPieces+i;     // tipo 0
    }
    return 1;
}
