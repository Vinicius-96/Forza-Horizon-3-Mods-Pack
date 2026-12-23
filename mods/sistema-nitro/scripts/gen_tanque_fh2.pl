#!/usr/bin/perl
# Tanque de nitro analógico no formato do FH2 (pedido do usuário, 21/12): arco fino por fora do mostrador, 4 segmentos, linha
# branca por dentro com as pontas viradas para fora. Reescreve o bloco do arco nos dois XAML de hud/fh3. Pode rodar de novo.
#   perl scripts/gen_tanque_fh2.pl && perl scripts/gen_hud_data.pl
use strict; use warnings; use File::Basename qw(dirname);
my ($CX, $CY) = (157, 170);              # centro do mostrador (Grid 312x312 com margem 0,14,-2,-14); raio externo dele: 141
my ($RL, $R0, $R1) = (148, 152.5, 166.5);# linha branca (centro) e faixa (dentro, fora): proporções medidas no print do FH2
my ($CAP0, $CAP1) = (49.6, 138.6);       # pontas da linha; ângulos em graus a partir de baixo, sentido horário
my ($A0, $A1, $GAP) = (51.4, 136.8, 1.0);
my $PAD = 3;                             # o jogo mede a máscara com ~3 px a mais de cada lado (medido na barra digital)
my $W = ($A1 - $A0 - 3 * $GAP) / 4; my $rad = atan2(1, 1) / 45;
sub pt { my ($r, $a) = @_; ($CX - $r * sin($a * $rad), $CY + $r * cos($a * $rad)) }
sub p { sprintf '%.2f,%.2f', pt(@_) }
my @item = (17, 18, 19, 20); my (@d, @m);
for my $i (0 .. 3) {
  my $g0 = $A0 + $i * ($W + $GAP); my $g1 = $g0 + $W;
  $d[$i] = sprintf 'M %s A %g,%g 0 0 1 %s L %s A %g,%g 0 0 0 %s Z', p($R1, $g0), $R1, $R1, p($R1, $g1), p($R0, $g1), $R0, $R0, p($R0, $g0);
  my (@x, @y); for my $r ($R0, $R1) { for my $k (0 .. 20) { my ($x, $y) = pt($r, $g0 + $W * $k / 20); push @x, $x; push @y, $y } }
  @x = sort { $a <=> $b } @x; @y = sort { $a <=> $b } @y;
  my ($x0, $y0, $w, $h) = ($x[0] - $PAD, $y[0] - $PAD, $x[-1] - $x[0] + 2 * $PAD, $y[-1] - $y[0] + 2 * $PAD);
  # reta do degradê: pelo meio do segmento, na direção do arco, com folga nas duas pontas
  my $mid = $g0 + $W / 2; my ($mx, $my) = pt(($R0 + $R1) / 2, $mid); my $half = $R1 * sin($W / 2 * $rad) + 5;   # 22/12: folga de 5 px (era 1,5): a caixa da máscara do jogo varia ~3 px
  my ($tx, $ty) = (-cos($mid * $rad), -sin($mid * $rad));
  $m[$i] = sprintf 'StartPoint="%.4f,%.4f" EndPoint="%.4f,%.4f"', ($mx - $half * $tx - $x0) / $w, ($my - $half * $ty - $y0) / $h, ($mx + $half * $tx - $x0) / $w, ($my + $half * $ty - $y0) / $h;
}
my $s = ' ' x 20; my $o = "${s}<!-- TANQUE FH2 (gerado por scripts/gen_tanque_fh2.pl): 4 segmentos; o X dos itens 17 a 20 = quanto cada um está cheio -->\n${s}<Canvas Width=\"312\" Height=\"312\" IsHitTestVisible=\"False\">\n";
my $v = 'Opacity="{Binding RPMGaugeNumbers[20].YPos}"';
$o .= "$s    <Path $v Data=\"$_\"><Path.Fill><SolidColorBrush Color=\"{StaticResource A_Color_Nitrous_Background}\"/></Path.Fill></Path>\n" for @d;
for my $i (0 .. 3) { my $x = "{Binding RPMGaugeNumbers[$item[$i]].XPos}";
  $o .= "$s    <Path Style=\"{StaticResource NosSegStyle@{[$i + 1]}}\" Data=\"$d[$i]\"><Path.OpacityMask><LinearGradientBrush $m[$i]><GradientStop Color=\"#00000000\" Offset=\"0\"/><GradientStop Color=\"#FF000000\" Offset=\"0\"/><GradientStop Color=\"#FF000000\" Offset=\"$x\"/><GradientStop Color=\"#00000000\" Offset=\"$x\"/></LinearGradientBrush></Path.OpacityMask></Path>\n" }   # 22/12: 1a parada transparente: antes da reta nada é pintado (tanque vazio sem resto de cor)
$o .= "$s    <!-- Ponta branca enquanto o nitro queima (item 16 Y): só no último segmento com nitro -->\n$s    <Canvas Opacity=\"{Binding RPMGaugeNumbers[16].YPos}\">\n";
for my $i (0 .. 3) { my $x = "{Binding RPMGaugeNumbers[$item[$i]].XPos}"; my $st = 'NosTipStyle' . ($i + 1);
  $o .= "$s        <Path Style=\"{StaticResource $st}\" Data=\"$d[$i]\"><Path.OpacityMask><LinearGradientBrush $m[$i]><GradientStop Color=\"#00000000\" Offset=\"0\"/><GradientStop Color=\"#FF000000\" Offset=\"$x\"/><GradientStop Color=\"#00000000\" Offset=\"$x\"/></LinearGradientBrush></Path.OpacityMask></Path>\n" }
$o .= "$s    </Canvas>\n";
$o .= sprintf "$s    <Path $v Stroke=\"#F2FFFFFF\" StrokeThickness=\"2.6\" StrokeLineJoin=\"Miter\" Data=\"M %s L %s A %g,%g 0 0 1 %s L %s\"/>\n", p($R1 + 1, $CAP0), p($RL, $CAP0), $RL, $RL, p($RL, $CAP1), p($R1 + 1, $CAP1);
$o .= "$s</Canvas>\n";
my $st = ''; my $dc = '{Binding Path=DataContext.RPMGaugeNumbers[%d].XPos, RelativeSource={RelativeSource AncestorType={x:Type UserControl}}}';
for my $i (1 .. 4) {   # NosFillStyle (cores dos temas) + segmento vazio some de vez
  $st .= sprintf "            <Style x:Key=\"NosSegStyle%d\" TargetType=\"Path\">\n                <Setter Property=\"Fill\"><Setter.Value><SolidColorBrush Color=\"#FF00FEEB\"/></Setter.Value></Setter>\n                <Style.Triggers>\n                    <DataTrigger Binding=\"$dc\" Value=\"1\"><Setter Property=\"Fill\"><Setter.Value><SolidColorBrush Color=\"#FFF4F444\"/></Setter.Value></Setter></DataTrigger>\n                    <DataTrigger Binding=\"$dc\" Value=\"2\"><Setter Property=\"Fill\"><Setter.Value><SolidColorBrush Color=\"#FF2DB2FF\"/></Setter.Value></Setter></DataTrigger>\n                    <DataTrigger Binding=\"$dc\" Value=\"0\"><Setter Property=\"Visibility\" Value=\"Collapsed\"/></DataTrigger>\n                </Style.Triggers>\n            </Style>\n", $i, 14, 14, $item[$i - 1];
}
for my $i (1 .. 4) { my $n = $i < 4 ? $item[$i] : 0;
  $st .= "            <Style x:Key=\"NosTipStyle$i\" TargetType=\"Path\">\n                <Setter Property=\"Fill\"><Setter.Value><SolidColorBrush Color=\"#FFFFFFFF\"/></Setter.Value></Setter>\n";
  $st .= "                <Setter Property=\"Visibility\" Value=\"Collapsed\"/>\n                <Style.Triggers>\n                    <DataTrigger Binding=\"{Binding Path=DataContext.RPMGaugeNumbers[$n].XPos, RelativeSource={RelativeSource AncestorType={x:Type UserControl}}}\" Value=\"0\"><Setter Property=\"Visibility\" Value=\"Visible\"/></DataTrigger>\n                </Style.Triggers>\n" if $n;
  $st .= "            </Style>\n" }
for my $f (map { dirname(dirname(__FILE__)) . "/hud/fh3/$_.xaml" } qw(HUDSpeedometerControl HUDSpeedometerControl_assets)) {
  open my $h, '<:raw', $f or die $f; local $/; my $t = <$h>; close $h; my $crlf = $t =~ s/\r\n/\n/g;
  my $n = $t =~ s/(?:<!-- NOS arch \(new design\)| {20}<!-- TANQUE FH2).*?\n {20}<\/Canvas>\n/$o/s; die "$f: bloco" unless $n;
  $n = $t =~ s/ {12}<Style x:Key="Nos(?:Glow|Tip|Seg)Style1".*<Style x:Key="Nos(?:Glow|Tip|Seg)Style\d".*?<\/Style>\n/$st/s; die "$f: estilos" unless $n;
  $t =~ s/\n/\r\n/g if $crlf; open $h, '>:raw', $f or die; print $h $t; close $h; print "$f ok\n";
}
open my $h, '>', $ENV{PREVIA} if $ENV{PREVIA}; print $h $o if $ENV{PREVIA};
