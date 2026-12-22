#!/usr/bin/perl
# trafego_patch.pl <Densities.xml> <saida.h>
# Gera, na hora de compilar e a partir da copia do jogo do proprio usuario, o AI/Densities.xml (GameTunableSettings.zip)
# sem trafego: em todas as densidades das duas listas, "traffic" (carros de trafego) e "festival" (drivatars que rodam
# pelo mundo), min e max viram 0, como o jogo ja faz nas estradas vazias ("empty"). Falha se o arquivo nao for o esperado.
use strict; use warnings;
my ($in, $out) = @ARGV;
die "uso: trafego_patch.pl <Densities.xml> <saida.h>\n" unless $in && $out;
open my $h, '<:raw', $in or die "$in: $!"; my $x = do { local $/; <$h> }; close $h;
my @lists = $x =~ /<DensityList cartype="(\w+)">/g;
die "$in: esperava as listas traffic e festival, achei (@lists)\n" unless "@lists" eq 'traffic festival';
my $total = () = $x =~ /<Density /g;
my $n = 0;
$x =~ s{(<Density [^>]*?)\bmin="[0-9.]+"(\s+)max="[0-9.]+"}{$n++; "$1min=\"0\"$2max=\"0\""}ge;
die "$in: troquei $n de $total densidades\n" unless $n == $total && $n >= 30;
die "$in: sobrou densidade diferente de zero\n" if $x =~ /\b(?:min|max)="(?!0")/;
my @b = unpack('C*', $x);
open my $o, '>', $out or die "$out: $!";
print $o "// Gerado por tools/trafego_patch.pl a partir da copia do jogo do usuario ($n densidades zeradas). Nao distribuir.\n#pragma once\n";
print $o "static const unsigned char kSemTrafego[" . scalar(@b) . "] = {\n";
for (my $i = 0; $i < @b; $i += 24) { print $o '  ', join(',', @b[$i .. ($i + 23 < $#b ? $i + 23 : $#b)]), ",\n"; }
print $o "};\n";
close $o;
print "trafego_patch: $n densidades zeradas (traffic + festival)\n";
