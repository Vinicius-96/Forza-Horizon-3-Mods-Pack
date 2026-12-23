// (fix 12) Why Windows didn't load a mod's DLL, in words: for platform.log (English, like the rest of it), and for the
// player (the MODS tab and the start-up notice).
#pragma once

#include <string>

namespace fh3platform {

struct LoadError {
    const char* log;      // what it means, for platform.log
    const char* player;   // for the player, UTF-8
    bool blocked;         // Windows refused the file itself (Smart App Control, a policy, the antivirus)
};

inline LoadError load_error(unsigned long e) {
    switch (e) {
    case 4551: // ERROR_SYSTEM_INTEGRITY_POLICY_VIOLATION
        return {"blocked by Windows Smart App Control / App Control: the file has no trusted signature and no known reputation",
                "O Windows barrou este mod (Controle Inteligente de Aplicativos): o arquivo não tem assinatura nem reputação conhecida", true};
    case 4556: case 4557: // ERROR_SYSTEM_INTEGRITY_REPUTATION_MALICIOUS, _PUA
        return {"blocked by Windows Smart App Control: the reputation service classes the file as unsafe",
                "O Windows barrou este mod: o serviço de reputação classificou o arquivo como inseguro", true};
    case 4558: case 4559: case 4580: case 4581: case 4582: // _DANGEROUS_EXT, _OFFLINE, _UNFRIENDLY_FILE, _UNATTAINABLE, _EXPLICIT_DENY_FILE
        return {"blocked by Windows Smart App Control: the reputation service refused the file or couldn't be reached",
                "O Windows barrou este mod: o serviço de reputação recusou o arquivo ou não respondeu", true};
    case 577:  // ERROR_INVALID_IMAGE_HASH
        return {"Windows couldn't verify the file's digital signature", "O Windows não conseguiu conferir a assinatura deste mod", true};
    case 225: case 226: // ERROR_VIRUS_INFECTED, ERROR_VIRUS_DELETED
        return {"the antivirus refused the file", "O antivírus barrou este mod", true};
    case 1260: // ERROR_ACCESS_DISABLED_BY_POLICY
        return {"blocked by a policy of this computer", "Uma política deste computador barrou este mod", true};
    case 5:    return {"access denied", "O Windows negou o acesso ao arquivo deste mod", false};
    case 32:   return {"the file is in use by another program", "O arquivo deste mod está em uso por outro programa", false};
    case 126:  return {"a DLL it depends on is missing", "Falta uma DLL de que este mod depende", false};
    case 127:  return {"a DLL it depends on is another version (a function is missing)", "Uma DLL de que este mod depende é de outra versão", false};
    case 193:  return {"not a 64-bit Windows DLL, or the file is damaged", "O arquivo deste mod está danificado ou não é de 64 bits", false};
    case 1114: return {"its start-up code (DllMain) failed", "O mod falhou ao iniciar", false};
    default:   return {"unknown reason", "O Windows não conseguiu carregar este mod", false};
    }
}

inline std::string load_error_player(unsigned long e) {
    return std::string(load_error(e).player) + " (erro " + std::to_string(e) + ").";
}

} // namespace fh3platform
