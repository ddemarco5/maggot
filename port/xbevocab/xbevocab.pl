#!/usr/bin/perl
# Recovers a weapon's FGameData vocabulary table out of the retail Xbox XBE.
#
#   FGameDataMap_t        = { cchar *pszTableName; TableEntry *pVocab; u32 nBytes; void *pDest; }  (16 bytes)
#   FGameData_TableEntry_t= { u32 nFlags; u16 nBytesForData; u8 uMin; u8 uMax; }                    (8 bytes)
#   type = nFlags & 0xFF : 0=STRING 1=FLOAT 2=WIDESTRING 3=end-of-table
use strict; use warnings;

my ($xbe, $tableName, $mode) = @ARGV;
die "usage: xbevocab.pl <default.xbe> <TableName> [--cpp]\n" unless $xbe && $tableName;
my $emitCpp = defined($mode) && $mode eq '--cpp';

open(my $F, "<:raw", $xbe) or die "open: $!";
my $d = do { local $/; <$F> }; close($F);
die "not an XBE\n" unless substr($d,0,4) eq "XBEH";

my $base     = unpack("V", substr($d,0x104,4));
my $nSect    = unpack("V", substr($d,0x11C,4));
my $sectVA   = unpack("V", substr($d,0x120,4));
printf "XBE base=0x%08x sections=%d\n", $base, $nSect;

# Section headers live in the header region, which is mapped at the base address.
my @sect;
for my $i (0 .. $nSect-1) {
    my $o = ($sectVA - $base) + $i*0x38;
    my ($flags,$va,$vsize,$raw,$rsize) = unpack("V5", substr($d,$o,20));
    push @sect, { va=>$va, vsize=>$vsize, raw=>$raw, rsize=>$rsize };
}

sub va2off { my $va=shift;
    for my $s (@sect) { return $s->{raw} + ($va - $s->{va}) if $va >= $s->{va} && $va < $s->{va}+$s->{vsize}; }
    return undef;
}
sub off2va { my $off=shift;
    for my $s (@sect) { return $s->{va} + ($off - $s->{raw}) if $off >= $s->{raw} && $off < $s->{raw}+$s->{rsize}; }
    return undef;
}

# Locate the table-name string, then the pointer to it (that pointer is field 0
# of an FGameDataMap_t).
my $strOff = index($d, "$tableName\0");
die "table name '$tableName' not found\n" if $strOff < 0;
my $strVA  = off2va($strOff);
die "string at $strOff is outside any section\n" unless defined $strVA;
printf "'%s' at offset %d (VA 0x%08x)\n", $tableName, $strOff, $strVA;

my $needle = pack("V", $strVA);
my $pos = 0;
while ((my $hit = index($d, $needle, $pos)) >= 0) {
    $pos = $hit + 1;
    my $hitVA = off2va($hit);
    next unless defined $hitVA;

    my ($vocabVA, $nBytes, $destVA) = unpack("V3", substr($d, $hit+4, 12));
    my $vocabOff = va2off($vocabVA);
    next unless defined $vocabOff;

    printf "\nmap entry at offset %d: vocab VA=0x%08x (offset %d) destBytes=%d\n",
           $hit, $vocabVA, $vocabOff, $nBytes;

    my @type = ('STRING','FLOAT','WSTRING','END');
    my @rows;
    for my $i (0 .. 199) {
        my ($flags,$size,$min,$max) = unpack("VvCC", substr($d, $vocabOff + $i*8, 8));
        my $t = $flags & 0xFF;
        last if $t >= 3;
        push @rows, [$i, $t, $flags, $size, $min, $max];
    }

    if ($emitCpp) {
        # Transcribe verbatim: nFlags is just a u32, so the recovered value can
        # be written out as-is rather than guessed back into symbolic names.
        printf "\n// %d fields, recovered from the retail executable.\n", scalar(@rows);
        printf "const FGameData_TableEntry_t <CLASS>::m_aUserPropVocab[] = {\n";
        for my $r (@rows) {
            my ($i,$t,$flags,$size,$min,$max) = @$r;
            printf "\t0x%08xu, %2d, %3d, %3d,\t// [%2d] %s%s\n",
                   $flags, $size, $min, $max, $i, $type[$t],
                   ($size == 8 ? " (paired: value + derived)" : "");
        }
        printf "\n\t// End of table:\n\tFGAMEDATA_VAR_TYPE_COUNT | 0, 0, 0, 0\n};\n";
    } else {
        for my $r (@rows) {
            my ($i,$t,$flags,$size,$min,$max) = @$r;
            printf "  [%2d] %-7s size=%-3d flags=0x%08x min=%-3d max=%-3d\n",
                   $i, $type[$t], $size, $flags, $min, $max;
        }
        printf "  [%2d] END\n", scalar(@rows);
    }
    printf "  => %d fields\n", scalar(@rows) unless $emitCpp;
    last;   # first plausible map entry is the one we want
}
