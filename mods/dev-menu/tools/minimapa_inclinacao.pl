#!/usr/bin/perl
# 1.26.0: SUBSTITUÍDO por src/gerador (C++): o Dev Menu monta isto ao rodar, a partir do jogo de quem instalou. Fica como referência.
# minimapa_inclinacao.pl <HUDAnnaControl.xaml> <saida.h> <graus>
# Gera, a partir da copia do jogo do usuario, o HUDAnnaControl.xaml com a camera do minimapa mais inclinada.
# O jogo usa MinElevation = MaxElevation = 60 (90 seria de cima). Distancia, FOV e tamanho ficam como no jogo.
use strict; use warnings;
my ($in, $out, $deg) = @ARGV;
die "uso: minimapa_inclinacao.pl <HUDAnnaControl.xaml> <saida.h> <graus>\n" unless $in && $out && $deg && $deg =~ /^\d+\.\d$/;
open my $h, '<:raw', $in or die "$in: $!"; my $x = do { local $/; <$h> }; close $h;
my $n = () = $x =~ /<local:MapViewControllerTrackingMiniMap /g;
die "$in: esperava 1 MapViewControllerTrackingMiniMap, achei $n\n" unless $n == 1;
for my $k (qw(MinElevation MaxElevation)) {
    my $c = () = $x =~ /\b$k="60\.0"/g;
    die "$in: esperava $k=\"60.0\" uma vez, achei $c\n" unless $c == 1;
    $x =~ s/\b$k="60\.0"/$k="$deg"/;
}
my @b = unpack('C*', $x);
open my $o, '>', $out or die "$out: $!";
print $o "// Gerado por tools/minimapa_inclinacao.pl a partir da copia do jogo do usuario. Nao distribuir.\n#pragma once\n";
print $o "static const unsigned char kHudAnna[" . scalar(@b) . "] = {\n";
for (my $i = 0; $i < @b; $i += 24) { print $o '  ', join(',', @b[$i .. ($i + 23 < $#b ? $i + 23 : $#b)]), ",\n"; }
print $o "};\n";
close $o;
