#!/usr/bin/perl
# Dumps a compiled game-data CSV (FDataGamFile) straight out of the master file.
#
#   csvdump.pl <mettlearms_xb.mst> <file.csv> [TableName]
#
# MST directory entry : char name[20]; u32 offset; u32 size; u32 x2
# FDataGamFile_Header : u32 nBytesInFile; u32 nNumTables; u32 paTables(ofs); u32 nFlags
# FDataGamFile_Table  : u32 pszKey(ofs); u32 nKeyLen; u16 nNumFields; u16 nIndex; u32 paFields(ofs)
# FDataGamFile_Field  : u32 nDataType (0 str,1 float,2 wstr); u32 value/ofs; u32 nStringLen
use strict; use warnings;

my ($mst, $name, $want) = @ARGV;
die "usage: csvdump.pl <mst> <file.csv> [TableName]\n" unless $mst && $name;
open(my $F, "<:raw", $mst) or die "open $mst: $!";
my $d = do { local $/; <$F> }; close($F);

my $p = index($d, "$name\0");
die "'$name' not in master file\n" if $p < 0;
my ($off, $size) = unpack("V2", substr($d, $p+20, 8));
my $f = substr($d, $off, $size);

my ($bytes, $nTables, $tabOfs) = unpack("V3", $f);
sub cstr { my $o = shift; my $e = index($f, "\0", $o); return substr($f, $o, $e-$o); }

for my $t (0 .. $nTables-1) {
    my ($keyOfs, $keyLen, $nFields, $idx, $fieldOfs) = unpack("VVvvV", substr($f, $tabOfs + $t*16, 16));
    my $key = cstr($keyOfs);
    next if defined $want && lc($key) ne lc($want);
    my @vals;
    for my $i (0 .. $nFields-1) {
        my ($type, $v, $len) = unpack("V3", substr($f, $fieldOfs + $i*12, 12));
        if    ($type == 0) { push @vals, '"' . cstr($v) . '"'; }
        elsif ($type == 1) { push @vals, sprintf("%g", unpack("f", pack("V", $v))); }
        else               { push @vals, "<wstr>"; }
    }
    printf "%-24s (%2d) %s\n", $key, $nFields, join(", ", map { "[$_]$vals[$_]" } 0..$#vals);
}
