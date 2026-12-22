// zip_jogo.h - lê arquivos da pasta media do jogo: soltos ou dentro dos .zip (guardado ou deflate).
// Usado pelo Dev Menu (DLL) e pelo gerador de linha de comando: nada do jogo vai junto do mod, tudo é lido da cópia de
// quem instalou. O conteúdo descompactado é conferido com o CRC-32 que o próprio .zip guarda.
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace gerador {

inline bool ler_arquivo(const std::wstring& path, std::vector<uint8_t>& out) {
    out.clear();
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz{};
    bool ok = GetFileSizeEx(f, &sz) && sz.QuadPart >= 0 && sz.QuadPart < (1LL << 31);
    if (ok) {
        out.resize(size_t(sz.QuadPart));
        size_t done = 0;
        while (ok && done < out.size()) {
            DWORD got = 0, want = DWORD(std::min<size_t>(out.size() - done, 1u << 24));
            ok = ReadFile(f, out.data() + done, want, &got, nullptr) && got == want;
            done += got;
        }
    }
    CloseHandle(f);
    if (!ok) out.clear();
    return ok;
}

// Grava em <path>.tmp e troca pelo nome final: um arquivo pela metade nunca fica com o nome certo.
inline bool gravar_arquivo(const std::wstring& path, const void* data, size_t size) {
    const std::wstring tmp = path + L".tmp";
    HANDLE f = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    bool ok = true;
    size_t done = 0;
    const uint8_t* p = static_cast<const uint8_t*>(data);
    while (ok && done < size) {
        DWORD put = 0, want = DWORD(std::min<size_t>(size - done, 1u << 24));
        ok = WriteFile(f, p + done, want, &put, nullptr) && put == want;
        done += put;
    }
    ok = ok && FlushFileBuffers(f);
    CloseHandle(f);
    if (ok) ok = MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!ok) DeleteFileW(tmp.c_str());
    return ok;
}

inline bool criar_pastas(const std::wstring& dir) {
    if (dir.empty()) return false;
    const DWORD a = GetFileAttributesW(dir.c_str());
    if (a != INVALID_FILE_ATTRIBUTES) return (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
    const size_t cut = dir.find_last_of(L"\\/");
    if (cut != std::wstring::npos && cut > 2 && !criar_pastas(dir.substr(0, cut))) return false;
    return CreateDirectoryW(dir.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS;
}

// ------------------------------------------------------------------------------------------------ CRC-32 (o do zip)
inline uint32_t crc32(const uint8_t* p, size_t n) {
    static uint32_t tab[256];
    static bool pronto = [] {
        for (uint32_t i = 0; i < 256; ++i) { uint32_t c = i; for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1; tab[i] = c; }
        return true;
    }();
    (void)pronto;
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) c = tab[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

// ------------------------------------------------------------------------------------------------ inflate (RFC 1951)
class Inflate {
public:
    static bool run(const uint8_t* in, size_t n, std::vector<uint8_t>& out, size_t esperado) {
        Inflate z(in, n, out);
        out.clear();
        out.reserve(esperado);
        return z.all() && out.size() == esperado;
    }

private:
    struct Huff { uint16_t count[16]; uint16_t sym[320]; };
    const uint8_t* in_; size_t n_, pos_ = 0; uint32_t bitbuf_ = 0; int bitcnt_ = 0; bool erro_ = false;
    std::vector<uint8_t>& out_;
    Inflate(const uint8_t* in, size_t n, std::vector<uint8_t>& out) : in_(in), n_(n), out_(out) {}

    int bits(int need) {
        uint32_t v = bitbuf_;
        while (bitcnt_ < need) {
            if (pos_ >= n_) { erro_ = true; return 0; }
            v |= uint32_t(in_[pos_++]) << bitcnt_;
            bitcnt_ += 8;
        }
        bitbuf_ = v >> need;
        bitcnt_ -= need;
        return int(v & ((1u << need) - 1));
    }
    static bool build(Huff& h, const uint8_t* len, int n) {
        std::memset(h.count, 0, sizeof h.count);
        for (int i = 0; i < n; ++i) h.count[len[i]]++;
        if (h.count[0] == n) return true;   // vazio: só erra se for usado
        int left = 1;
        for (int l = 1; l < 16; ++l) { left <<= 1; left -= h.count[l]; if (left < 0) return false; }
        uint16_t offs[16]; offs[1] = 0;
        for (int l = 1; l < 15; ++l) offs[l + 1] = uint16_t(offs[l] + h.count[l]);
        for (int i = 0; i < n; ++i) if (len[i]) h.sym[offs[len[i]]++] = uint16_t(i);
        return true;
    }
    int decode(const Huff& h) {
        int code = 0, first = 0, index = 0;
        for (int l = 1; l < 16; ++l) {
            code |= bits(1);
            if (erro_) return -1;
            const int count = h.count[l];
            if (code - count < first) return h.sym[index + (code - first)];
            index += count; first += count; first <<= 1; code <<= 1;
        }
        return -1;
    }
    bool stored() {
        bitbuf_ = 0; bitcnt_ = 0;
        if (pos_ + 4 > n_) return false;
        const unsigned len = in_[pos_] | (in_[pos_ + 1] << 8), nlen = in_[pos_ + 2] | (in_[pos_ + 3] << 8);
        pos_ += 4;
        if (len != (~nlen & 0xFFFF) || pos_ + len > n_) return false;
        out_.insert(out_.end(), in_ + pos_, in_ + pos_ + len);
        pos_ += len;
        return true;
    }
    bool codes(const Huff& lit, const Huff& dist) {
        static const uint16_t lbase[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
        static const uint8_t lext[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
        static const uint16_t dbase[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
        static const uint8_t dext[30] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
        for (;;) {
            int s = decode(lit);
            if (s < 0) return false;
            if (s < 256) { out_.push_back(uint8_t(s)); continue; }
            if (s == 256) return true;
            s -= 257;
            if (s >= 29) return false;
            const int len = lbase[s] + bits(lext[s]);
            const int ds = decode(dist);
            if (ds < 0 || ds >= 30) return false;
            const size_t d = size_t(dbase[ds] + bits(dext[ds]));
            if (erro_ || d > out_.size()) return false;
            const size_t from = out_.size() - d;
            for (int i = 0; i < len; ++i) out_.push_back(out_[from + size_t(i)]);
        }
    }
    bool fixed() {
        static Huff lit, dist;
        static bool pronto = [] {
            uint8_t l[288];
            int i = 0;
            for (; i < 144; ++i) l[i] = 8;
            for (; i < 256; ++i) l[i] = 9;
            for (; i < 280; ++i) l[i] = 7;
            for (; i < 288; ++i) l[i] = 8;
            build(lit, l, 288);
            for (i = 0; i < 30; ++i) l[i] = 5;
            build(dist, l, 30);
            return true;
        }();
        (void)pronto;
        return codes(lit, dist);
    }
    bool dynamic() {
        static const uint8_t order[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
        const int nlen = bits(5) + 257, ndist = bits(5) + 1, ncode = bits(4) + 4;
        if (erro_ || nlen > 286 || ndist > 30) return false;
        uint8_t lengths[320] = {};
        for (int i = 0; i < ncode; ++i) lengths[order[i]] = uint8_t(bits(3));
        Huff lencode, lit, dist;
        if (erro_ || !build(lencode, lengths, 19)) return false;
        int idx = 0;
        while (idx < nlen + ndist) {
            int s = decode(lencode);
            if (s < 0) return false;
            if (s < 16) { lengths[idx++] = uint8_t(s); continue; }
            uint8_t v = 0; int rep;
            if (s == 16) { if (!idx) return false; v = lengths[idx - 1]; rep = 3 + bits(2); }
            else if (s == 17) rep = 3 + bits(3);
            else rep = 11 + bits(7);
            if (erro_ || idx + rep > nlen + ndist) return false;
            while (rep--) lengths[idx++] = v;
        }
        if (!lengths[256]) return false;
        if (!build(lit, lengths, nlen) || !build(dist, lengths + nlen, ndist)) return false;
        return codes(lit, dist);
    }
    bool all() {
        int last;
        do {
            last = bits(1);
            const int type = bits(2);
            if (erro_) return false;
            bool ok = type == 0 ? stored() : type == 1 ? fixed() : type == 2 ? dynamic() : false;
            if (!ok || erro_) return false;
        } while (!last);
        return true;
    }
};

// ------------------------------------------------------------------------------------------------ .zip
class Zip {
public:
    bool abrir(const std::wstring& path) {
        nomes_.clear();
        if (!ler_arquivo(path, d_) || d_.size() < 22) return false;
        size_t e = d_.size() - 22;
        const size_t fim = d_.size() > 22 + 65535 ? d_.size() - 22 - 65535 : 0;
        for (;; --e) {
            if (u32(e) == 0x06054b50u) break;
            if (e == fim) return false;
        }
        const unsigned total = u16(e + 10);
        size_t p = u32(e + 16);
        for (unsigned i = 0; i < total; ++i) {
            if (p + 46 > d_.size() || u32(p) != 0x02014b50u) return false;
            Item it;
            it.metodo = u16(p + 10); it.crc = u32(p + 16); it.comp = u32(p + 20); it.tam = u32(p + 24);
            const unsigned nl = u16(p + 28), xl = u16(p + 30), cl = u16(p + 32);
            it.local = u32(p + 42);
            if (p + 46 + nl > d_.size()) return false;
            it.nome.assign(reinterpret_cast<const char*>(&d_[p + 46]), nl);
            nomes_.push_back(it);
            p += 46 + nl + xl + cl;
        }
        return true;
    }
    // nome como está no .zip (barras normais, maiúsculas importam)
    bool ler(const char* nome, std::vector<uint8_t>& out) const {
        out.clear();
        for (const Item& it : nomes_) {
            if (it.nome != nome) continue;
            const size_t h = it.local;
            if (h + 30 > d_.size() || u32(h) != 0x04034b50u) return false;
            const size_t ini = h + 30 + u16(h + 26) + u16(h + 28);
            if (ini + it.comp > d_.size()) return false;
            if (it.metodo == 0) {
                if (it.comp != it.tam) return false;
                out.assign(d_.begin() + ptrdiff_t(ini), d_.begin() + ptrdiff_t(ini + it.tam));
            } else if (it.metodo == 8) {
                if (!Inflate::run(&d_[ini], it.comp, out, it.tam)) { out.clear(); return false; }
            } else return false;
            if (crc32(out.data(), out.size()) != it.crc) { out.clear(); return false; }
            return true;
        }
        return false;
    }
    std::vector<std::string> lista() const { std::vector<std::string> r; for (const Item& it : nomes_) r.push_back(it.nome); return r; }

private:
    struct Item { std::string nome; uint32_t crc = 0, comp = 0, tam = 0, local = 0; unsigned metodo = 0; };
    std::vector<uint8_t> d_;
    std::vector<Item> nomes_;
    uint32_t u32(size_t o) const { uint32_t v; std::memcpy(&v, &d_[o], 4); return v; }
    unsigned u16(size_t o) const { return unsigned(d_[o]) | (unsigned(d_[o + 1]) << 8); }
};

// Pasta media do jogo. 1.26.1: primeiro a pasta Mount que a Mod Platform informa (game_dir): quem inicia o jogo por
// outro executável (ex.: azimuth.exe fora da Mount) não tem a media ao lado do exe. Depois, ao lado do executável.
inline std::wstring pasta_media_do_jogo(const wchar_t* mount = nullptr) {
    if (mount && *mount) {
        const std::wstring m = std::wstring(mount) + L"\\media";
        const DWORD am = GetFileAttributesW(m.c_str());
        if (am != INVALID_FILE_ATTRIBUTES && (am & FILE_ATTRIBUTE_DIRECTORY)) return m;
    }
    wchar_t exe[MAX_PATH * 2] = {};
    const DWORD n = GetModuleFileNameW(nullptr, exe, DWORD(std::size(exe)));
    if (!n || n >= std::size(exe)) return {};
    std::wstring d(exe, n);
    const size_t cut = d.find_last_of(L"\\/");
    if (cut == std::wstring::npos) return {};
    d = d.substr(0, cut) + L"\\media";
    const DWORD a = GetFileAttributesW(d.c_str());
    return (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) ? d : std::wstring();
}

}  // namespace gerador
