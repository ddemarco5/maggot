#!/usr/bin/perl
# Lists the native functions retail's compiled scripts (.sma) ask for, and which
# of them the game doesn't register - an unregistered native is a NULL call in
# amx_Callback (a hard crash) the moment a script uses it.
#
#   scriptnatives.pl <mettlearms_xb.mst> <src dir>
#
# MST directory entry : char name[20]; u32 offset; u32 size; u32 x2
# AMX_HEADER          : i32 size; u16 magic; u8 file_version; u8 amx_version; i16 flags;
#                       i16 defsize; i32 cod; i32 dat; i32 hea; i32 stp; i32 cip;
#                       i16 num_publics; i32 publics; i16 num_natives; i32 natives; ...
# AMX_FUNCSTUB        : u32 address; char name[20]
use strict;
use warnings;

my ($mst, $srcdir) = @ARGV;
die "usage: scriptnatives.pl <mst> <src dir>\n" unless $mst && $srcdir;

# ---- what the game registers -------------------------------------------------
my %registered;
my @sources;
for my $dir ("$srcdir/App/ma", "$srcdir/App/ma/Ai", "$srcdir/Lib/Fang2") {
    opendir(my $D, $dir) or next;
    push @sources, map { "$dir/$_" } grep { /\.(cpp|c)$/i } readdir($D);
    closedir($D);
}
for my $file (@sources) {
    open(my $F, "<", $file) or next;
    my $text = do { local $/; <$F> };
    close($F);
    # { "name", function }, inside AMX_NATIVE_INFO tables (and core/console tables in amx)
    # the tables are plain "name", &function pairs
    while ($text =~ /"([A-Za-z_][A-Za-z0-9_]*)"\s*,\s*&?[A-Za-z_][A-Za-z0-9_:]*\s*[,}]/g) {
        $registered{$1} = 1;
    }
}
printf("%d native names registered in the source\n", scalar keys %registered);

# ---- what the scripts want ---------------------------------------------------
open(my $F, "<:raw", $mst) or die "open $mst: $!";
my $d = do { local $/; <$F> };
close($F);

my (%wanted, %missing);
my $nScripts = 0;

# walk the whole directory: names are 20 bytes, followed by offset/size
my $pos = 0;
while ($pos + 32 <= length($d)) {
    my $name = substr($d, $pos, 20);
    if ($name =~ /^([A-Za-z0-9_\-.\$]+)\0/) {
        my $file = $1;
        my ($off, $size) = unpack("V2", substr($d, $pos + 20, 8));
        if ($file =~ /\.sma$/i && $off > 0 && $size > 32 && $off + $size <= length($d)) {
            my $amx = substr($d, $off, $size);
            my ($hsize, $magic) = unpack("Vv", $amx);
            if ($magic == 0xf1e0 || $magic == 0xf1e1 || $magic == 0xf1e2) {
                my $num_natives = unpack("v", substr($amx, 38, 2));
                my $natives = unpack("V", substr($amx, 40, 4));
                $nScripts++;
                for my $i (0 .. $num_natives - 1) {
                    my $stub = $natives + $i * 24;
                    last if $stub + 24 > length($amx);
                    my $nm = substr($amx, $stub + 4, 20);
                    $nm =~ s/\0.*$//s;
                    next unless length $nm;
                    $wanted{$nm}{$file} = 1;
                    $missing{$nm}{$file} = 1 unless $registered{$nm};
                }
            }
        }
    }
    $pos += 4;
}

printf("%d scripts, %d distinct natives used\n", $nScripts, scalar keys %wanted);
if (!%missing) {
    print "every native the scripts use is registered\n";
    exit 0;
}
print "\nNOT REGISTERED (a script calling one of these crashes in amx_Callback):\n";
for my $nm (sort keys %missing) {
    my @files = sort keys %{ $missing{$nm} };
    my $shown = join(", ", @files[0 .. ($#files > 5 ? 5 : $#files)]);
    $shown .= sprintf(", ... (%d scripts)", scalar @files) if @files > 6;
    printf("  %-24s %s\n", $nm, $shown);
}
