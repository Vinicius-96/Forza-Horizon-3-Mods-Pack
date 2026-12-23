# Compilar, assinar e distribuir

Para quem compila ou publica estes mods. O Controle Inteligente de Aplicativos (Smart App Control, SAC) fica **sempre ligado**.

## Compilar

```powershell
.\infra\BaixarFerramentas.ps1          # só na primeira vez: llvm-mingw e CMake oficiais, com SHA-256 conferido
.\infra\Compilar.ps1 -Conferir         # tudo, do zero, duas vezes (os arquivos têm de sair idênticos)
.\infra\Compilar.ps1 -Id dev-menu      # só um
```

Ferramentas: llvm-mingw 20261215 (clang, UCRT, x64) e CMake 4.5.2, em `tools\`. Não precisa de administrador nem de Visual Studio.
Resultado: `build-infra\saida\<id>\` e `manifesto.json` (versão, SHA-256, testes, assinatura, resposta do Windows).

O pipeline reprova: arquivo que não é x64, sem ASLR/DEP, com seção gravável e executável, sem versão ou com versão diferente da
registrada, sem as exportações, com dependência fora do Windows, compilação não reproduzível ou teste com falha.

## Instalar, voltar, diagnosticar

Compilar funciona em qualquer pasta. Os comandos abaixo só servem com o conteúdo deste repositório copiado para dentro da pasta do
Azimuth (onde fica o `azimuth.exe`): é lá que eles procuram o jogo e os mods.

```powershell
.\infra\Instalar.ps1 -Id dev-menu      # jogo fechado; pergunta ao Windows antes; faz cópia; confere o hash; volta sozinho se falhar
.\infra\Instalar.ps1 -Listar           # cópias guardadas em backups\instalacoes
.\infra\Instalar.ps1 -Voltar <nome>
.\infra\Diagnostico.ps1                # 0 = tudo certo, 1 = avisos, 2 = erros
```

## Por que o Windows barra uma DLL nova

O SAC aceita um arquivo se (a) o serviço de reputação da Microsoft o conhece como seguro ou (b) ele tem assinatura de uma autoridade
do programa Microsoft Trusted Root. A resposta é por **hash**: cada compilação diferente é um arquivo desconhecido. Aqui o mesmo
arquivo já foi recusado às 17:42 e aceito às 17:49 sem mudar um byte, e outro continua recusado.

Regras do projeto:

1. **Uma compilação por versão.** Fonte igual gera arquivo igual (sem data dentro), então a resposta já obtida continua valendo.
2. **Nunca recompile só para tentar outra resposta.** Isso é contornar a proteção. Confira o MESMO arquivo mais tarde.
3. **Nunca instale o que foi recusado.** O `Instalar.ps1` já não deixa; a versão boa continua no lugar.
4. Nunca desligar, pôr em avaliação, criar exclusão ou mudar política. Nada de certificado raiz próprio no Windows.

| Sintoma | Significado | O que fazer |
|---|---|---|
| "Imagem incorreta" 0xc0e90002 ao abrir | `DINPUT8.dll` ou `winmm.dll` recusada | `Instalar.ps1 -Voltar`, depois `Diagnostico.ps1` |
| Jogo abre sem um mod, com aviso | DLL desse mod recusada (erro 4551) | voltar a versão anterior desse mod |
| Erro 193 | arquivo corrompido ou não é x64 | instalar de novo |
| Erro 126 | falta uma DLL de que ele depende | `Diagnostico.ps1` |

Eventos do Windows: Visualizador de Eventos > Microsoft-Windows-CodeIntegrity/Operational, IDs 3077 e 3033.

## Assinatura digital (requisito externo, ainda não atendido)

Hoje nenhuma DLL é assinada. É a única solução duradoura, e depende de um certificado de uma autoridade confiável. Certificado feito em
casa (self-signed) **não** é aceito pelo SAC. Opções vistas em 23/12/2026 (confirme preço e regras antes):

| Opção | Situação para este projeto |
|---|---|
| Azure Artifact Signing (~US$ 10/mês) | pessoas físicas só EUA/Canadá; empresas EUA, Canadá, UE e Reino Unido. Não atende o Brasil |
| Certificado OV (~US$ 150 a 300/ano, com token ou nuvem) | atende; exige validação de identidade |
| SignPath Foundation (grátis, código aberto) | exige licença OSI em tudo, sem partes proprietárias, compilação automática verificável, versão já publicada. O Nitro tem arquivos derivados do jogo: possível impedimento |
| Certum Open Source (nuvem, a partir de € 49) | aceita pessoa física; a aceitação pelo SAC **não foi confirmada** |

Com o certificado no repositório de certificados do usuário (ou no token):

```powershell
$env:FH3_CERT_THUMBPRINT = '<impressão digital>'     # nunca no código nem no registro
.\infra\Compilar.ps1 -Assinar
```

O caminho da assinatura está escrito, mas só foi exercitado sem certificado. Prefira RSA. Assinar muda o hash: instale o que saiu assinado.

## Publicar (só com autorização do dono)

1. `Compilar.ps1 -Conferir` com 0 falhas e teste no jogo.
2. Montar numa pasta à parte e procurar dados pessoais, certificados e arquivos do jogo.
3. Atualizar README, CORRECOES-PTBR/CHANGELOG e a lista de SHA-256.
4. Não republicar Opções Extras/NoPause: não têm licença que permita.
5. GitHub Actions: `.github/workflows/compilar.yml` só compila e testa a cada mudança; não publica nem usa segredos.
