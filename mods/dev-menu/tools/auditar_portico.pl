use strict;
use warnings;
# Leitura apenas. Argumento: diretório ribbon_00 da Austrália.
my $dir = shift or die "Informe ribbon_00\n";
sub read_file {
    open my $f, '<:raw', "$dir/$_[0]" or die "$_[0]: $!";
    local $/;
    return scalar <$f>;
}
my $xml = read_file('GameObjs.xml');
my $pvs = read_file('Australia_00.pvs');
my %stats;
while ($xml =~ m{<Obj GameplayID="((?:FINISH|START)_LINE_\d+)">(.*?)</Obj>}sg) {
    my ($name,$body) = ($1,$2);
    my ($loc) = $body =~ /LocatorTableIndex value="(\d+)"/;
    my $offset = index($pvs,"$name\0");
    $stats{$loc}{total}++;
    $stats{$loc}{named}++ if $offset >= 0;
    printf "%s loc=%d PVS=%d\n",$name,$loc,$offset if $name =~ /_(1371|2500|4005)$/;
}
for my $loc (sort keys %stats) {
    printf "loc=%d nomes literais PVS/XML=%d/%d\n",$loc,$stats{$loc}{named}//0,$stats{$loc}{total};
}
# Primeiro bloco do SVPF v65. Não interpretar o índice espacial posterior.
my ($magic,$version,$count) = unpack('a4Vx28V',$pvs);
my $patched=$count==53789;
die "PVS diferente\n" unless $magic eq 'SVPF' && $version == 65 && ($count == 53783 || $patched);
my %new=map {$_=>1} (32901,33592,35893,36257,11896,11271);
my $pos = 40;
for my $i (0..$count-1) {
    my ($w,$box,$flag) = unpack('f<a40C',substr($pvs,$pos+60,45));
    die "Registro inválido $i\n" unless abs($w-1)<0.001 && $flag<=1;
    $pos+=105;
    next unless $flag;
    my $n = ord substr($pvs,$pos++,1);
    my $off = $pos;
    my @routes = unpack("v$n",substr($pvs,$off,2*$n));
    my $str = $off+2*$n+4;
    my $end = index($pvs,"\0",$str);
    die "Nome inválido $i\n" if $end<0 || $end-$str>150;
    $pos = $end+1;
    next unless grep { $_==2500 || $_==4005 || $_==2501 } @routes;
    my @v = unpack('f<8V2',$box);
    if ($i>=53783) {
        die "Rota ou modelo" unless "@routes" eq '2501' && delete $new{$v[8]};
        my $key=substr($pvs,$str,$end-$str);
        die "Chave" unless $key eq ($v[8]==11271?'FINISH_LINE_2501':'');
        my @m=unpack('f<16',substr($pvs,$off-106,64));
        for my $j (0..2) {
            my $x=4448.058*$m[$j]+102.15*$m[4+$j]-4328.206*$m[8+$j]+$m[12+$j];
            die "Posição" if abs($x-(4282.852,156.21,-4696.679)[$j])>0.001;
            my $len=$m[$j]**2+$m[4+$j]**2+$m[8+$j]**2;
            die "Escala" if abs($len-1)>0.00001;
        }
        if ($key) {
            for my $j (0..2) {
                my $z=-0.155206*$m[$j]+0.987882*$m[8+$j];
                die "Orientação" if abs($z-(0.419198,0,0.907895)[$j])>0.00001;
            }
        }
    }
    printf "0x%X id=%u [%.1f %.1f %.1f] [%.1f %.1f %.1f] rotas=@routes\n",
        $off,$v[8],@v[0..2,4..6];
}
die "Fim do bloco inesperado\n" unless $pos==0x578485+($patched?694:0);
if ($patched) {
    my $orig=shift or die "Indique também ribbon_00 original\n";
    die "Registros ausentes" if keys %new;
    substr($pvs,0x578485,694)='';
    substr($pvs,36,4)=pack('V',53783);
    $dir=$orig;
    die "Dados originais alterados" unless $pvs eq read_file('Australia_00.pvs');
    $xml=~s{    <Obj GameplayID="FINISH_LINE_2501">.*?</Obj>\r?\n}{}s or die "Falta XML";
    die "XML original alterado" unless $xml eq read_file('GameObjs.xml');
    print "PVS e XML originais recuperados byte a byte\n";
}
print "$count registros conferidos\n";
