#!/usr/bin/perl
# 1.26.0: SUBSTITUÍDO por src/gerador (C++): o Dev Menu monta isto ao rodar, a partir do jogo de quem instalou. Fica como referência.
# minimapa_patch.pl <saida.h> <mapa_grande.xml> <minimapa.xml> <nome_c> [<mapa_grande.xml> <minimapa.xml> <nome_c> ...]
# Gera, na hora de compilar e a partir da copia do jogo do proprio usuario, os perfis do minimapa (HUD) com a camada
# de fundo do mapa grande (o terreno desenhado, em tiles: Data_Bound\Map_*\N.png). Copia o PRIMEIRO
# <Group name="background" > ... </Group> do perfil do mapa grande e o poe no fim do perfil do minimapa (sort_order 0
# e 1: fica embaixo das estradas e dos icones). Confere tudo e falha se os arquivos nao forem os esperados.
use strict; use warnings;
my $out = shift @ARGV;
die "uso: minimapa_patch.pl <saida.h> (<mapa.xml> <hud.xml> <nome>)+\n" unless $out && @ARGV && @ARGV % 3 == 0;
sub slurp { my ($f) = @_; open my $h, '<:raw', $f or die "$f: $!"; local $/; my $d = <$h>; close $h; $d }
open my $o, '>', $out or die "$out: $!";
print $o "// Gerado por tools/minimapa_patch.pl a partir da copia do jogo do usuario. Nao distribuir.\n#pragma once\n";
while (my ($map, $hud, $name) = splice @ARGV, 0, 3) {
    my $m = slurp($map); my $h = slurp($hud);
    $m =~ /(<Group name="background" >.*?<\/Group>)/s or die "$map: camada background nao encontrada\n";
    my $bg = $1;
    die "$map: background sem tiles\n" unless $bg =~ /type="tiles"/ && $bg =~ /Data_Bound\\Map_/;
    # 1.2.0: alta resolução. Na Austrália a camada mais detalhada (3.png, 8x8 tiles de 1024 px) só aparece com a câmera
    # a menos de 4000 m (VisibleRange); no minimapa ela fica sempre ligada, como já é na Montanha e na Ilha.
    $bg =~ s{\s*<VisibleRange [^>]*/>}{}g;
    die "$hud: ja tem background\n" if $h =~ /name="background"/;
    my $n = () = $h =~ /<\/Profile>/g;
    die "$hud: esperava 1 perfil, achei $n\n" unless $n == 1;
    $h =~ s{(\s*</Profile>)}{\r\n\r\n    <!-- Desbloqueio de Menus: fundo do mapa grande no minimapa -->\r\n    $bg$1} or die;
    my @b = unpack('C*', $h);
    print $o "static const unsigned char $name\[" . scalar(@b) . "] = {\n";
    for (my $i = 0; $i < @b; $i += 24) { print $o '  ', join(',', @b[$i .. ($i + 23 < $#b ? $i + 23 : $#b)]), ",\n"; }
    print $o "};\n";
}
close $o;
