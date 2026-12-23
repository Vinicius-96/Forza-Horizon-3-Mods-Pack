#!/usr/bin/perl
# Aplica a tradução pt-BR do NitroSystem II: cada par [arquivo, original, tradução] deve casar exatamente 1 vez.
use strict; use warnings;
my $root = shift or die "uso: traduz.pl <pasta do NitroSystemII-ptBR>\n";
my @t = (
 # ---- página MODS (nitro_mod.cpp) ----
 ['src/nitro_mod.cpp','info.description      = "Fast & Furious style nitro: buy the Nitrous Kit in the garage, hold LB to boost. Flames, NOS gauge, camera effects, sound and rumble.";',
  'info.description      = "Nitro estilo Velozes e Furiosos: compre o Kit de Nitro na garagem e segure LB para acelerar. Chamas, medidor de NOS, efeitos de câmera, som e vibração.";'],
 ['src/nitro_mod.cpp','"Nitro System";','"Sistema de Nitro";'],
 ['src/nitro_mod.cpp','"Enable or disable Fast & Furious Nitro. Needs the Nitrous Kit (Garage > Upgrades > Custom upgrade > Engine) on the car."',
  '"Liga ou desliga o nitro estilo Velozes e Furiosos. O carro precisa do Kit de Nitro (Garagem > Upgrades > Upgrade personalizado > Motor)."'],
 ['src/nitro_mod.cpp','"Nitro Debug Overlay";','"Sobreposição de Depuração do Nitro";'],
 ['src/nitro_mod.cpp','"Draws nitro and flame debug info over the game (needs borderless/windowed mode)."',
  '"Desenha informações de depuração do nitro e das chamas sobre o jogo (precisa do modo janela ou janela sem bordas)."'],
 ['src/nitro_mod.cpp','"Backfire on All Cars";','"Estouro no Escapamento em Todos os Carros";'],
 ['src/nitro_mod.cpp','"Lets every car backfire, which the nitro exhaust flames need. Off leaves the game\'s own backfire settings alone. Takes effect after a restart."',
  '"Permite que todo carro solte estouros no escapamento, o que as chamas do nitro precisam. Desligado mantém os estouros originais do jogo. Vale após reiniciar o jogo."'],
 ['src/nitro_mod.cpp','"Refill Nitro on Race Start";','"Recarregar Nitro ao Iniciar Corrida";'],
 ['src/nitro_mod.cpp','"Fills the nitro tank when a race starts, you quit one, you change car or you fast travel."',
  '"Enche o tanque de nitro quando uma corrida começa, quando você sai de uma, troca de carro ou usa a viagem rápida."'],
 ['src/nitro_mod.cpp','"Refund Nitro on Rewind";','"Devolver Nitro ao Rebobinar";'],
 ['src/nitro_mod.cpp','"Rewinding gives back the nitro you used since the point you rewind to."',
  '"Ao rebobinar, devolve o nitro usado desde o ponto para onde você voltou."'],
 ['src/nitro_mod.cpp','"Nitro Controller Rumble";','"Vibração do Controle no Nitro";'],
 ['src/nitro_mod.cpp','"Rumbles the controller while Nitro is active. The game\'s own rumble isn\'t affected."',
  '"Faz o controle vibrar enquanto o nitro está ativo. A vibração do próprio jogo não muda."'],
 ['src/nitro_mod.cpp','"Hide Nitro Gauge Without Kit (after a restart)";','"Ocultar Medidor sem Kit (após reiniciar)";'],
 ['src/nitro_mod.cpp','"On (default): the NOS gauge frame is hidden on cars without a Nitrous Kit. Off: an empty frame stays."',
  '"Ligado (padrão): o medidor de NOS some nos carros sem Kit de Nitro. Desligado: fica uma moldura vazia."'],
 ['src/nitro_mod.cpp','"Nitro Button";','"Botão do Nitro";'],
 ['src/nitro_mod.cpp','"Which controller button burns the nitro. Pick one the game doesn\'t use while driving (LB by default). "',
  '"Qual botão do controle aciona o nitro. Escolha um que o jogo não use ao dirigir (LB por padrão). "'],
 ['src/nitro_mod.cpp','"Applies right away.";','"Vale na hora.";'],
 ['src/nitro_mod.cpp','"LS Click", "RS Click", "D-Pad Up", "D-Pad Down",',
  '"Clique LS", "Clique RS", "Direcional Cima", "Direcional Baixo",'],
 ['src/nitro_mod.cpp','"D-Pad Left", "D-Pad Right", "Back", "Start", "LT", "RT"};',
  '"Direcional Esquerda", "Direcional Direita", "Back", "Start", "LT", "RT"};'],
 ['src/nitro_mod.cpp','{"Engine Power", "FH2 NitroSystem"};','{"Potência do Motor", "NitroSystem do FH2"};'],
 ['src/nitro_mod.cpp','"Boost Method";','"Método de Impulso";'],
 ['src/nitro_mod.cpp','"How the nitro makes the car faster. Engine Power: more engine torque (the original; it goes through the gears and tyres). FH2 NitroSystem: the speed is pushed along the car\'s nose, like the FH2 mod (its strength is the FH2 NitroSystem Strength row)."',
  '"Como o nitro deixa o carro mais rápido. Potência do Motor: mais torque no motor (o original; passa pelas marchas e pneus). NitroSystem do FH2: o carro é empurrado na direção do bico, como no mod do FH2 (a força fica na linha Força do NitroSystem do FH2)."'],
 ['src/nitro_mod.cpp','{"Hot Wheels Boost Flames", "Backfire Flames"};','{"Chamas do Boost Hot Wheels", "Chamas de Estouro"};'],
 ['src/nitro_mod.cpp','"Flame Effect";','"Efeito das Chamas";'],
 ['src/nitro_mod.cpp','"Which of the game\'s exhaust effects the nitro flames use. Hot Wheels Boost Flames: the effect of the Hot Wheels speed boost, drawn the way the game draws it; it keeps working when a muffler is knocked off. Backfire Flames: the original look."',
  '"Qual efeito de escapamento do jogo as chamas do nitro usam. Chamas do Boost Hot Wheels: o efeito do boost de velocidade do Hot Wheels, desenhado como o jogo desenha; continua funcionando quando o silenciador cai. Chamas de Estouro: o visual original."'],
 ['src/nitro_mod.cpp','"Boost Look Intensity";','"Intensidade Visual do Boost";'],
 ['src/nitro_mod.cpp','"How strongly the nitro looks like the game\'s own boost (Flame Effect: Hot Wheels Boost Flames): the crisp white flame, the camera pulling back and the motion blur all follow this. 100% is the game\'s full boost, 0% turns it off."',
  '"O quanto o nitro se parece com o boost do próprio jogo (Efeito das Chamas: Chamas do Boost Hot Wheels): a chama branca, o recuo da câmera e o desfoque de movimento seguem este valor. 100% é o boost completo do jogo, 0% desliga."'],
 ['src/nitro_mod.cpp','"FH2 NitroSystem Strength";','"Força do NitroSystem do FH2";'],
 ['src/nitro_mod.cpp','"How hard the FH2 NitroSystem boost method pushes (only used with Boost Method: FH2 NitroSystem). 1.00 (the maximum) is the strength the FH2 mod had; the default is 0.30."',
  '"A força do empurrão no método NitroSystem do FH2 (só vale com Método de Impulso: NitroSystem do FH2). 1.00 (o máximo) é a força do mod do FH2; o padrão é 0.30."'],
 ['src/nitro_mod.cpp','"HUD Theme";','"Tema do HUD";'],
 ['src/nitro_mod.cpp','"The colour of the NOS gauge: FH3 (cyan like the gear), FH2 (yellow) or FH2 Fast & Furious (blue-cyan). Applies right away."',
  '"A cor do medidor de NOS: FH3 (ciano como a marcha), FH2 (amarelo) ou FH2 Velozes e Furiosos (azul-ciano). Vale na hora."'],
 ['src/nitro_mod.cpp','{"FH3 (Gear Cyan)", "FH2 (Yellow)", "FH2 Fast & Furious (Blue)"};','{"FH3 (Ciano da Marcha)", "FH2 (Amarelo)", "FH2 Velozes e Furiosos (Azul)"};'],
 ['src/nitro_mod.cpp','"Nitro Tank Capacity (sec)";','"Capacidade do Tanque de Nitro (s)";'],
 ['src/nitro_mod.cpp','"Total seconds of continuous boost available in a full tank (5 s by default)."',
  '"Total de segundos de nitro contínuo num tanque cheio (5 s por padrão)."'],
 ['src/nitro_mod.cpp','"Nitro Buildup Time (sec)";','"Tempo de Acionamento do Nitro (s)";'],
 ['src/nitro_mod.cpp','"Time taken to ramp up to full boost torque (Spire default: 0.5s)."',
  '"Tempo até o nitro chegar ao torque máximo (padrão Spire: 0,5 s)."'],
 ['src/nitro_mod.cpp','"Nitro Recharge Rate";','"Taxa de Recarga do Nitro";'],
 ['src/nitro_mod.cpp','"Seconds of nitro restored per second while not boosting."',
  '"Segundos de nitro recuperados por segundo enquanto ele não está em uso."'],
 ['src/nitro_mod.cpp','"Nitro Sound Volume";','"Volume do Som do Nitro";'],
 ['src/nitro_mod.cpp','"Volume of the boost and stop sounds. The game\'s own volume sliders don\'t change them."',
  '"Volume dos sons de acionar e parar o nitro. Os controles de volume do jogo não mudam esses sons."'],
 ['src/nitro_mod.cpp','"Nitro Camera Shake";','"Tremor da Câmera no Nitro";'],
 ['src/nitro_mod.cpp','"How much the camera shakes while Nitro is active, in the driver, hood, bumper and chase views. 0 turns it off."',
  '"O quanto a câmera treme com o nitro ativo, nas câmeras de cockpit, capô, para-choque e perseguição. 0 desliga."'],
 ['src/nitro_mod.cpp','"Nitro Wider FOV";','"Campo de Visão Maior no Nitro";'],
 ['src/nitro_mod.cpp','"How much wider the field of view gets while Nitro is active, in the driver, hood, bumper and chase views. 0 turns it off."',
  '"O quanto o campo de visão abre com o nitro ativo, nas câmeras de cockpit, capô, para-choque e perseguição. 0 desliga."'],
 ['src/nitro_mod.cpp','"Nitro Blue Vignette";','"Vinheta Azul no Nitro";'],
 ['src/nitro_mod.cpp','"A pulsing blue vignette at the screen edges while Nitro is active."',
  '"Uma vinheta azul pulsando nas bordas da tela enquanto o nitro está ativo."'],
 ['src/nitro_mod.cpp','"Nitro Speed Lines";','"Linhas de Velocidade no Nitro";'],
 ['src/nitro_mod.cpp','"Thin blue streaks flying out toward the screen edges while Nitro is active, in step with the car\'s speed, like in Need for Speed Unbound."',
  '"Riscos azuis finos voando para as bordas da tela com o nitro ativo, no ritmo da velocidade do carro, como em Need for Speed Unbound."'],
 # ---- kit de nitro na garagem ----
 ['src/nitro_mod.cpp','{"Stock Nitrous Kit", "Street Nitrous Kit", "Sport Nitrous Kit", "Race Nitrous Kit"};',
  '{"Kit de Nitro de Série", "Kit de Nitro de Rua", "Kit de Nitro Esportivo", "Kit de Nitro de Corrida"};'],
 ['src/nitro_mod.cpp','tname = L"Nitrous Kit";','tname = fh3_wide("Kit de Nitro");'],
 ['src/nu_sql.h','if(key==NU_KEY_TYPE_NAME)return "Nitrous Kit";','if(key==NU_KEY_TYPE_NAME)return "Kit de Nitro";'],
 ['src/nu_sql.h','"Nitrous oxide injection. Hold the nitro button while driving; a higher stage pushes harder."',
  '"Injeção de óxido nitroso. Segure o botão do nitro; quanto maior o estágio, mais forte."'],
 ['src/nu_sql.h','if(key==NU_KEY_PART_NAME)return "Stock Nitrous Kit";','if(key==NU_KEY_PART_NAME)return "Kit de Nitro de Série";'],
 ['src/nu_sql.h','{"Stock Nitrous Kit","Street Nitrous Kit","Sport Nitrous Kit","Race Nitrous Kit"};',
  '{"Kit de Nitro de Série","Kit de Nitro de Rua","Kit de Nitro Esportivo","Kit de Nitro de Corrida"};'],
 ['src/nu_sql.h','if(!lvl)nu_adds(&b,"No nitrous system fitted.");','if(!lvl)nu_adds(&b,"Nenhum sistema de nitro instalado.");'],
 ['src/nu_sql.h','nu_adds(&b,"Nitrous, stage ");nu_addn(&b,lvl);nu_adds(&b,": ");nu_addx(&b,cfg->tenths[lvl]);',
  'nu_adds(&b,"Nitro, estágio ");nu_addn(&b,lvl);nu_adds(&b,": impulso de ");nu_addx(&b,cfg->tenths[lvl]);'],
 ['src/nu_sql.h','nu_adds(&b," push, ");nu_addn(&b,cfg->seconds);nu_adds(&b," s tank.");',
  'nu_adds(&b,", tanque de ");nu_addn(&b,cfg->seconds);nu_adds(&b," s.");'],
 ['src/nu_sql.h','/* The text of one of our keys (ASCII, at most 95 characters), or NULL.',
  '/* The text of one of our keys (UTF-8, pt-BR, at most 95 bytes), or NULL.'],
 # ---- UTF-8 -> UTF-16 correto (o original alargava byte a byte, o que quebra acentos) ----
 ['src/nitro_mod.cpp','static std::wstring fh3_wide(const char* s) { std::wstring w; while (*s) w.push_back((wchar_t)(unsigned char)*s++); return w; }',
  "// pt-BR: decodifica UTF-8 de verdade (o original alargava byte a byte, o que estragava os acentos).\n"
  .'static std::wstring fh3_wide(const char* s) { std::wstring w; int i = 0; while (s[i]) w.push_back((wchar_t)nu_utf8_next(s, &i)); return w; }'],
 ['src/nu_upgrade.h','if (t) while (t[i] && i < 99) { o[i] = (uint16_t)(unsigned char)t[i]; i++; }',
  "int j = 0;   /* pt-BR: t é UTF-8; i conta bytes lidos, j caracteres escritos */\n"
  .'        if (t) while (t[i] && j < 99) o[j++] = (uint16_t)nu_utf8_next(t, &i);'],
 ['src/nu_upgrade.h','        o[i] = 0;'."\n".'    }'."\n".'}',
  '        o[j] = 0;'."\n".'    }'."\n".'}'],
 ['src/nu_sql.h','static void nu_addx(NuBuf *b,int tenths){',
  "/* pt-BR: próximo caractere (BMP) de um texto UTF-8; avança *i. Bytes inválidos viram '?'. */\n"
  ."static unsigned nu_utf8_next(const char *s,int *i){\n"
  ."    const unsigned char *u=(const unsigned char *)s+*i;\n"
  ."    if(u[0]<0x80){*i+=1;return u[0];}\n"
  ."    if((u[0]&0xE0)==0xC0&&(u[1]&0xC0)==0x80){*i+=2;return ((u[0]&0x1Fu)<<6)|(u[1]&0x3Fu);}\n"
  ."    if((u[0]&0xF0)==0xE0&&(u[1]&0xC0)==0x80&&(u[2]&0xC0)==0x80){*i+=3;return ((u[0]&0x0Fu)<<12)|((u[1]&0x3Fu)<<6)|(u[2]&0x3Fu);}\n"
  ."    *i+=1;return '?';\n"
  ."}\n\n"
  .'static void nu_addx(NuBuf *b,int tenths){'],
 # ---- testes ----
 ['tests/test_nu.cpp',"assert(t[0]=='N'&&t[8]=='K');             /* Nitrous Kit */",
  "assert(t[0]=='K'&&t[7]=='N'&&t[12]==0);  /* Kit de Nitro */"],
 ['tests/test_nu.cpp',"t=nu_lookup_hook(NULL,5,0xA4D3); assert(t[0]=='N'&&t[15]=='3'&&t[18]=='1'&&t[19]=='.'&&t[20]=='6');    /* \"Nitrous, stage 3: 1.6x ...\" */",
  "t=nu_lookup_hook(NULL,5,0xA4D3); assert(t[0]=='N'&&t[10]==0xE1&&t[15]=='3'&&t[29]=='1'&&t[30]=='.'&&t[31]=='6');    /* \"Nitro, estágio 3: impulso de 1.6x ...\" (á decodificado) */"],
);
my %f;
for my $e (@t) {
  my ($file,$from,$to)=@$e; my $p="$root/$file";
  $f{$p} //= do { local $/; open my $h,'<:raw',$p or die "$p: $!"; <$h> };
  if ($f{$p} =~ /\r\n/) { s/(?<!\r)\n/\r\n/g for $from, $to; }   # arquivos com CRLF
  my $n = () = $f{$p} =~ /\Q$from\E/g;
  die "ERRO: '$from' casou $n vezes em $file\n" unless $n==1;
  $f{$p} =~ s/\Q$from\E/$to/;
}
for my $p (keys %f){ open my $h,'>:raw',$p or die; print $h $f{$p}; close $h; print "ok $p\n"; }
print scalar(@t)." trocas aplicadas\n";
