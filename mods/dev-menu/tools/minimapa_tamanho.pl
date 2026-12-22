#!/usr/bin/perl
# minimapa_tamanho.pl <HUDAnnaControl.xaml> <saida.h>
# Gera, na hora de compilar e a partir da copia do jogo do proprio usuario, o HUDAnnaControl.xaml (minimapa) com uma
# ScaleTransform no LayoutRoot, ancorada no canto de baixo a esquerda (RenderTransformOrigin 0,1), para o minimapa
# inteiro (mapa, bordas, norte, ANNA) crescer junto. A escala fica como o marcador @@ESCALA@@; o mod troca pelo
# tamanho escolhido (1.25, 1.5, 1.75) antes de entregar o arquivo ao jogo. A camera (300-500 m) nao muda.
use strict; use warnings;
my ($in, $out) = @ARGV;
die "uso: minimapa_tamanho.pl <HUDAnnaControl.xaml> <saida.h>\n" unless $in && $out;
open my $h, '<:raw', $in or die "$in: $!"; my $x = do { local $/; <$h> }; close $h;
my $root = '<Grid x:Name="LayoutRoot" Style="{StaticResource A_Style_FrameworkElement_HideIfOff}">';
my $c = () = $x =~ /\Q$root\E/g;
die "$in: esperava o LayoutRoot uma vez, achei $c\n" unless $c == 1;
my $n = () = $x =~ /<local:MapViewControllerTrackingMiniMap /g;
die "$in: esperava 1 MapViewControllerTrackingMiniMap, achei $n\n" unless $n == 1;
my $new = '<Grid x:Name="LayoutRoot" Style="{StaticResource A_Style_FrameworkElement_HideIfOff}" RenderTransformOrigin="0,1">'
        . "\n        <Grid.RenderTransform>\n            <TransformGroup>\n                <ScaleTransform ScaleX=\"\@\@ESCALA\@\@\" ScaleY=\"\@\@ESCALA\@\@\"/>\n"
        . "                <SkewTransform/>\n                <RotateTransform/>\n                <TranslateTransform/>\n            </TransformGroup>\n        </Grid.RenderTransform>";
$x =~ s/\Q$root\E/$new/;
my @b = unpack('C*', $x);
open my $o, '>', $out or die "$out: $!";
print $o "// Gerado por tools/minimapa_tamanho.pl a partir da copia do jogo do usuario. Nao distribuir.\n#pragma once\n";
print $o "static const unsigned char kHudAnna[" . scalar(@b) . "] = {\n";
for (my $i = 0; $i < @b; $i += 24) { print $o '  ', join(',', @b[$i .. ($i + 23 < $#b ? $i + 23 : $#b)]), ",\n"; }
print $o "};\n";
close $o;
print "minimapa_tamanho: LayoutRoot com escala \@\@ESCALA\@\@\n";
