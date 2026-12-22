#!/usr/bin/perl
# 1.26.0: SUBSTITUÍDO por src/gerador (C++): o Dev Menu monta isto ao rodar, a partir do jogo de quem instalou. Fica como referência.
# minimapa_inteiro.pl <HUDAnnaControl.xaml> <saida.h> <graus>
# Minimapa inteiro (1.20.2): aro completo, mapa na posicao do jogo, botao ANNA fora do circulo, no canto inferior direito, brilho separado.
# Gera kHudAnnaInteiro60 e kHudAnnaInteiroIncl (<graus>) a partir da copia do jogo do usuario. Falha se algo nao bater.
use strict; use warnings;
my ($in, $out, $deg) = @ARGV; die "uso\n" unless $deg;
open my $h, '<:raw', $in or die "$in: $!"; my $x = do { local $/; <$h> }; close $h;
sub troca { my ($a, $b) = @_; my $n = () = $x =~ /\Q$a\E/g; die "esperava 1 de [$a], achei $n\n" unless $n == 1; $x =~ s/\Q$a\E/$b/; }
troca('<Setter Property="StartAngle" Value="213"/>', '<Setter Property="StartAngle" Value="180"/>');
troca('<Setter Property="EndAngle" Value="148"/>', '<Setter Property="EndAngle" Value="180"/>');
# O Extra Options (winmm.dll) troca, ao carregar, o bloco <Decorator x:Name="HUDAnnaControl_ANNAStatus" ...</Decorator> por uma copia
# propria com a posicao do jogo. Por isso o deslocamento fica num Grid em volta, que ele nao toca. No Grid, A_Brush_Outline vira a
# imagem Blank do jogo: o brilho de aro que o Extra Options poe ao lado do botao sairia deslocado.
troca('<Decorator x:Name="HUDAnnaControl_ANNAStatus"', '<Grid x:Name="DevMenuAnna" Margin="184,0,0,-4"><Grid.Resources><ImageBrush x:Key="A_Brush_Outline" ImageSource="/ForzaUI;component/Textures/Anthem/Blank.png"/></Grid.Resources><Decorator x:Name="HUDAnnaControl_ANNAStatus"');
{ my $i = index($x, '<Decorator x:Name="HUDAnnaControl_ANNAStatus"'); my $j = index($x, '</Decorator>', $i); die "bloco ANNA inesperado\n" if $i < 0 || $j < 0 || substr($x, $i + 1, $j - $i) =~ /<Decorator/; substr($x, $j + 12, 0) = '</Grid>'; }
troca('Margin="57,0,0,-10"', 'Margin="241,0,0,-14"');
troca('x:Name="HUDAnnaControl_EdgeGlowANNAOnly" Style="{StaticResource A_Style_FrameworkElement_ShowIfANNAOnly}"', 'x:Name="HUDAnnaControl_EdgeGlowANNAOnly" Style="{StaticResource A_Style_FrameworkElement_HideIfMapOnly}"');
# 1.20.3: azul da ANNA (brilho do aro e do botao, opcao destacada e escolhida) no ciano do cambio e do nitro.
troca('<Color x:Key="A_Color_Minimap_EdgeActive">#FF00d2ff</Color>', '<Color x:Key="A_Color_Minimap_EdgeActive">#FF00FEEB</Color>');
troca('<Color x:Key="A_Color_ItemSelected">#FF00c6ff</Color>', '<Color x:Key="A_Color_ItemSelected">#FF00FEEB</Color>');
troca('<Color x:Key="A_Color_ItemHighlighted">#FF00c6ff</Color>', '<Color x:Key="A_Color_ItemHighlighted">#FF00FEEB</Color>');
open my $o, '>', $out or die "$out: $!";
print $o "// Gerado por tools/minimapa_inteiro.pl a partir da copia do jogo do usuario. Nao distribuir.\n#pragma once\n";
sub grava { my ($nome, $t) = @_; my @b = unpack('C*', $t); print $o "static const unsigned char $nome\[" . scalar(@b) . "] = {\n"; for (my $i = 0; $i < @b; $i += 24) { print $o '  ', join(',', @b[$i .. ($i + 23 < $#b ? $i + 23 : $#b)]), ",\n"; } print $o "};\n"; }
grava('kHudAnnaInteiro60', $x);
troca('MinElevation="60.0"', "MinElevation=\"$deg\""); troca('MaxElevation="60.0"', "MaxElevation=\"$deg\"");
grava('kHudAnnaInteiroIncl', $x);
