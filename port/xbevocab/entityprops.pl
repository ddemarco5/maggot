#!/usr/bin/perl
# Lists the entity properties ("Max User Properties") retail's levels set, and
# which of them nothing in the source interprets. An unhandled property is a
# line of the level's own data thrown away - the log says
# "Unknown command 'x'" and the entity quietly keeps the source's default.
#
#   entityprops.pl <mettlearms_xb.mst> <src dir> [-v]
#
# Entity properties are stored as small compiled game-data files (the same
# FDataGamFile format csvdump.pl reads) embedded in the .wld entries, so this
# walks the whole master file looking for their headers rather than parsing the
# world format:
#
# FDataGamFile_Header : u32 nBytesInFile; u32 nNumTables; u32 paTables(ofs); u32 nFlags
# FDataGamFile_Table  : u32 pszKey(ofs); u32 nKeyLen; u16 nNumFields; u16 nIndex; u32 paFields(ofs)
# FDataGamFile_Field  : u32 nDataType (0 str, 1 float, 2 wstr); u32 value/ofs; u32 nStringLen
#
# A blob only counts when every table in it parses and one of them is "type" or
# "name", which is what an entity's property block always carries.
use strict;
use warnings;

my ($mst, $srcdir, $verbose) = @ARGV;
die "usage: entityprops.pl <mst> <src dir> [-v]\n" unless $mst && $srcdir;
$verbose = defined($verbose) && $verbose eq "-v";

# ---- what the source interprets ---------------------------------------------
my %known;
my @sources;
for my $dir ("$srcdir/App/ma", "$srcdir/App/ma/Ai", "$srcdir/Lib/Fang2") {
    opendir(my $D, $dir) or next;
    push @sources, map { "$dir/$_" } grep { /\.(cpp|c|h)$/i } readdir($D);
    closedir($D);
}
for my $file (@sources) {
    open(my $F, "<", $file) or next;
    my $text = do { local $/; <$F> };
    close($F);

    # if( !fclib_stricmp( CEntityParser::m_pszTableName, "Name" ) )
    while ($text =~ /m_pszTableName\s*,\s*"([A-Za-z_][A-Za-z0-9_]*)"/g) { $known{lc $1} = 1; }
    while ($text =~ /"([A-Za-z_][A-Za-z0-9_]*)"\s*,\s*m_pszTableName/g) { $known{lc $1} = 1; }

    # BuilderHelp tables: "AI_ATTACKWHO", FANG_OFFSETOF(CAIBuilder, m_uBrainFlags), ...
    while ($text =~ /"([A-Za-z_][A-Za-z0-9_]*)"\s*,\s*FANG_OFFSETOF/g) { $known{lc $1} = 1; }

    # fgamedata_GetFirstTableHandle( hFile, "name" ) and the static name strings next to it
    while ($text =~ /GetFirstTableHandle\s*\([^,]+,\s*"([A-Za-z_][A-Za-z0-9_]*)"/g) { $known{lc $1} = 1; }
}
printf("%d property names handled in the source\n", scalar keys %known);

# ---- what the data sets ------------------------------------------------------
open(my $F, "<:raw", $mst) or die "open $mst: $!";
my $d = do { local $/; <$F> };
close($F);
my $len = length($d);

my (%used, %examples, %entities);
my $nBlobs = 0;

sub cstr {
    my ($base, $ofs) = @_;
    return undef if $ofs <= 0 || $base + $ofs >= $len;
    my $e = index($d, "\0", $base + $ofs);
    return undef if $e < 0 || $e - ($base + $ofs) > 64;
    my $s = substr($d, $base + $ofs, $e - $base - $ofs);
    return ($s =~ /^[ -~]*$/) ? $s : undef;
}

for (my $base = 0; $base + 16 <= $len; $base += 4) {
    my ($nbytes, $ntables, $tabofs, $flags) = unpack("V4", substr($d, $base, 16));

    next unless $tabofs == 16 && $ntables > 1 && $ntables < 64 && $flags == 0;
    next unless $nbytes > 16 + $ntables * 16 && $nbytes < 65536;
    next unless $base + $nbytes <= $len;

    my (@tables, $bOk, $bIsEntity);
    $bOk = 1; $bIsEntity = 0;

    for my $i (0 .. $ntables - 1) {
        my $o = $base + $tabofs + $i * 16;
        my ($key, $keylen, $nfields, $idx, $fldofs) = unpack("V2vvV", substr($d, $o, 16));
        my $name = cstr($base, $key);
        if (!defined($name) || length($name) != $keylen || $nfields > 64 || $fldofs > 0x10000) {
            $bOk = 0; last;
        }
        $bIsEntity = 1 if lc($name) eq "type" || lc($name) eq "name";

        my @vals;
        for my $f (0 .. $nfields - 1) {
            # the field array and the strings sit past nBytesInFile, so only the
            # end of the file bounds them
            my $fo = $base + $fldofs + $f * 12;
            if ($fo + 12 > $len) { $bOk = 0; last; }
            my ($dt, $val, $slen) = unpack("V3", substr($d, $fo, 12));
            if ($dt == 0) {
                my $s = cstr($base, $val);
                if (!defined $s) { $bOk = 0; last; }
                push @vals, $s;
            } elsif ($dt == 1) {
                push @vals, sprintf("%g", unpack("f", substr($d, $fo + 4, 4)));
            } elsif ($dt == 2) {
                push @vals, "(wstr)";
            } else {
                $bOk = 0; last;
            }
        }
        last unless $bOk;
        push @tables, [ $name, \@vals ];
    }

    next unless $bOk && $bIsEntity && @tables;

    $nBlobs++;
    my ($entName) = map { $_->[1][0] } grep { lc($_->[0]) eq "name" } @tables;
    for my $t (@tables) {
        my ($name, $vals) = @$t;
        $used{lc $name}++;
        if (!$known{lc $name}) {
            $examples{lc $name} ||= join(", ", @$vals);
            $entities{lc $name} ||= [];
            push @{ $entities{lc $name} }, $entName if defined($entName) && @{ $entities{lc $name} } < 4;
        }
    }
    # skip most of this blob (nBytesInFile stops short of the strings), staying
    # on a 4-byte boundary - the next blob's header is aligned
    $base = ( ( $base + $nbytes ) & ~3 ) - 4;
}

printf("%d entity property blocks, %d distinct properties\n", $nBlobs, scalar keys %used);

my @missing = sort { $used{$b} <=> $used{$a} || $a cmp $b } grep { !$known{$_} } keys %used;
if (!@missing) {
    print "every property the data sets is interpreted\n";
    exit 0;
}

print "\nNOT INTERPRETED (the level sets these and the game ignores them):\n";
for my $name (@missing) {
    my $who = $entities{$name} && @{ $entities{$name} } ? join(", ", @{ $entities{$name} }) : "";
    printf("  %-32s %5d  e.g. [%s]%s\n", $name, $used{$name}, $examples{$name},
           $who ? "  on $who" : "");
}

if ($verbose) {
    print "\nINTERPRETED:\n";
    for my $name (sort { $used{$b} <=> $used{$a} || $a cmp $b } grep { $known{$_} } keys %used) {
        printf("  %-32s %5d\n", $name, $used{$name});
    }
}
