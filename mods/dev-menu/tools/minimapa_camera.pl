#!/usr/bin/perl
# minimapa_camera.pl <HUDAnnaControl.xaml> <saida.h>
# Gera, na hora de compilar e a partir da copia do jogo do proprio usuario, o HUDAnnaControl.xaml com a camera do
# minimapa mais alta, para o mapa nao ficar esticado.
#
# Conta: o minimapa tem 300 px e FOV 55 -> distancia focal 150 / tan(27,5) = 288 px. Os tiles mais detalhados da
# Australia tem 2,44 m por pixel. No centro, metros por pixel = distancia / 288 -> 1:1 a partir de 703 m. Com a camera
# inclinada a 60 graus a borda de baixo fica a 0,77 da distancia -> 1:1 em todo o minimapa a partir de 914 m.
# O jogo usa 300 m (parado) a 500 m (rapido); aqui 920 m a 1530 m (mesma proporcao) e MaxiumProjectionSize na mesma
# escala (2400 -> 7344) para nao cortar a area vista.
use strict; use warnings;
my ($in, $out) = @ARGV;
die "uso: minimapa_camera.pl <HUDAnnaControl.xaml> <saida.h>\n" unless $in && $out;
open my $h, '<:raw', $in or die "$in: $!"; my $x = do { local $/; <$h> }; close $h;
my %want = (MinDistance => ['300.0', '920.0'], MaxDistance => ['500.0', '1530.0'], MaxiumProjectionSize => ['2400', '7344']);
my $n = () = $x =~ /<local:MapViewControllerTrackingMiniMap /g;
die "$in: esperava 1 MapViewControllerTrackingMiniMap, achei $n\n" unless $n == 1;
for my $k (sort keys %want) {
    my ($old, $new) = @{$want{$k}};
    my $c = () = $x =~ /\b$k="\Q$old\E"/g;
    die "$in: esperava $k=\"$old\" uma vez, achei $c\n" unless $c == 1;
    $x =~ s/\b$k="\Q$old\E"/$k="$new"/;
}
my @b = unpack('C*', $x);
open my $o, '>', $out or die "$out: $!";
print $o "// Gerado por tools/minimapa_camera.pl a partir da copia do jogo do usuario. Nao distribuir.\n#pragma once\n";
print $o "static const unsigned char kHudAnna[" . scalar(@b) . "] = {\n";
for (my $i = 0; $i < @b; $i += 24) { print $o '  ', join(',', @b[$i .. ($i + 23 < $#b ? $i + 23 : $#b)]), ",\n"; }
print $o "};\n";
close $o;
print "minimapa_camera: camera 920-1530 m\n";
