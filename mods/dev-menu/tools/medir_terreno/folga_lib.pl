use strict; our(@t,@g); open F,'terr.csv'; while(<F>){chomp; my @a=split/;/; push @t,\@a if $a[3]=~/bush/} for my $f('cam.csv','pista.csv'){open F,$f; while(<F>){chomp; push @t,[split/;/]}} open F,'grid.csv'; while(<F>){chomp; push @g,[split/;/]}
# plano local ponderado
sub h{my($l,$q,$skip)=@_; my @n=sort{$a->[0]<=>$b->[0]}map{[ ($_->[0]-$l)**2+($_->[1]-$q)**2,$_]}grep{!$skip||$_!=$skip}@t; @n=@n[0..7]; my($sw,$s,$min)=(0,0,sqrt $n[0][0]); 
 my @M=([0,0,0,0],[0,0,0,0],[0,0,0,0]); for(@n){my $w=1/($_->[0]+4); my @v=(1,$_->[1][0]-$l,$_->[1][1]-$q); for my $i(0..2){for my $j(0..2){$M[$i][$j]+=$w*$v[$i]*$v[$j]} $M[$i][3]+=$w*$v[$i]*$_->[1][2]}} $M[1][1]+=.02;$M[2][2]+=.02;
 for my $i(0..2){my $p=$M[$i][$i]; $_/=$p for @{$M[$i]}; for my $k(0..2){next if $k==$i; my $f=$M[$k][$i]; $M[$k][$_]-=$f*$M[$i][$_] for 0..3}} return ($M[0][3],$min)}
1;
