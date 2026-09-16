#!/usr/bin/perl
# Checks the native functions retail's compiled scripts (.sma) call against the
# ones the game registers:
#
#  1. natives nothing registers - an unregistered native was a NULL call in
#     amx_Callback (a hard crash) the moment a script used it;
#  2. natives called with a different number of arguments than the source's
#     SCRIPT_CHECK_NUM_PARAMS expects. That macro only prints - the native runs
#     anyway - so more arguments means retail's version does something this one
#     doesn't, and fewer means this one reads whatever is on the stack as the
#     missing ones;
#  3. natives with no count check that read further into aParams than some
#     call site passes, and don't look at aParams[0] to find out.
#
#   scriptnatives.pl <mettlearms_xb.mst> <src dir> [-v]
#   scriptnatives.pl <mettlearms_xb.mst> <src dir> --calls <native>
#
# --calls prints every call of one native with the arguments as pushed, first
# argument first: numbers, "strings" when a constant is the address of one in
# the script's data, and g<addr> / l<ofs> for globals and locals. That is how
# a native's real signature is read when the source doesn't have it.
#
# MST directory entry : char name[20]; u32 offset; u32 size; u32 x2
# AMX_HEADER          : i32 size; u16 magic; u8 file_version; u8 amx_version; i16 flags;
#                       i16 defsize; i32 cod; i32 dat; i32 hea; i32 stp; i32 cip;
#                       i16 num_publics; i32 publics; i16 num_natives; i32 natives; ...
# AMX_FUNCSTUB        : u32 address; char name[20]
#
# A native call compiles to: push the arguments, PUSH.C <argument bytes>,
# SYSREQ.C <native index>, STACK <argument bytes + 4>.
use strict;
use warnings;

my ($mst, $srcdir, $verbose, $callsOf) = @ARGV;
die "usage: scriptnatives.pl <mst> <src dir> [-v | --calls <native>]\n" unless $mst && $srcdir;
if (defined($verbose) && $verbose eq "--calls") {
    die "--calls needs a native name\n" unless defined $callsOf;
    $verbose = 0;
} else {
    $callsOf = undef;
    $verbose = defined($verbose) && $verbose eq "-v";
}

# ---- what the game registers, and what each native expects --------------------
my %registered;     # native name -> implementing function (as written in the table)
my %funcinfo;       # function name (last component) -> { check => N, maxidx => N, variadic => 0/1 }
my @sources;
for my $dir ("$srcdir/App/ma", "$srcdir/App/ma/Ai", "$srcdir/Lib/Fang2", "$srcdir/Lib/SmallAMX") {
    opendir(my $D, $dir) or next;
    push @sources, map { "$dir/$_" } grep { /\.(cpp|c)$/i } readdir($D);
    closedir($D);
}
for my $file (@sources) {
    open(my $F, "<", $file) or next;
    my $text = do { local $/; <$F> };
    close($F);

    # { "name", &function }, inside AMX_NATIVE_INFO tables (and core/console tables in amx)
    while ($text =~ /"([A-Za-z_][A-Za-z0-9_]*)"\s*,\s*&?([A-Za-z_][A-Za-z0-9_:]*)\s*[,}]/g) {
        $registered{$1} = $2;
    }

    # cell AMX_NATIVE_CALL Class::Func(AMX *pAMX, cell *aParams) { ... } up to the next one
    my @defs;
    while ($text =~ /AMX_NATIVE_CALL\s+([A-Za-z_][A-Za-z0-9_:]*)\s*\(\s*AMX\s*\*\s*\w*\s*,\s*(?:const\s+)?cell\s*\*\s*(\w+)\s*\)\s*\{/g) {
        push @defs, [ $1, $2, pos($text) ];
    }
    for my $i (0 .. $#defs) {
        my ($func, $param, $start) = @{ $defs[$i] };
        my $end = $i < $#defs ? $defs[$i + 1][2] : length($text);
        my $body = substr($text, $start, $end - $start);
        my %info = ( check => undef, maxidx => 0, variadic => 0 );
        if ($body =~ /SCRIPT_CHECK_NUM_PARAMS\s*\(\s*"[^"]*"\s*,\s*(\d+)\s*\)/) {
            $info{check} = $1;
        }
        while ($body =~ /\b\Q$param\E\s*\[\s*(\d+)\s*\]/g) {
            $info{variadic} = 1 if $1 == 0;
            $info{maxidx} = $1 if $1 > $info{maxidx};
        }
        (my $short = $func) =~ s/.*:://;
        $funcinfo{$short} = \%info;
    }
}
printf("%d native names registered in the source\n", scalar keys %registered);

# ---- what the scripts want ---------------------------------------------------
open(my $F, "<:raw", $mst) or die "open $mst: $!";
my $d = do { local $/; <$F> };
close($F);

# opcode numbers (amx.c's OPCODE enum) and how many cells follow each
my @opnames = qw(NONE LOAD_PRI LOAD_ALT LOAD_S_PRI LOAD_S_ALT LREF_PRI LREF_ALT LREF_S_PRI LREF_S_ALT
    LOAD_I LODB_I CONST_PRI CONST_ALT ADDR_PRI ADDR_ALT STOR_PRI STOR_ALT STOR_S_PRI STOR_S_ALT
    SREF_PRI SREF_ALT SREF_S_PRI SREF_S_ALT STOR_I STRB_I LIDX LIDX_B IDXADDR IDXADDR_B ALIGN_PRI
    ALIGN_ALT LCTRL SCTRL MOVE_PRI MOVE_ALT XCHG PUSH_PRI PUSH_ALT PUSH_R PUSH_C PUSH PUSH_S POP_PRI
    POP_ALT STACK HEAP PROC RET RETN CALL CALL_PRI JUMP JREL JZER JNZ JEQ JNEQ JLESS JLEQ JGRTR JGEQ
    JSLESS JSLEQ JSGRTR JSGEQ SHL SHR SSHR SHL_C_PRI SHL_C_ALT SHR_C_PRI SHR_C_ALT SMUL SDIV SDIV_ALT
    UMUL UDIV UDIV_ALT ADD SUB SUB_ALT AND OR XOR NOT NEG INVERT ADD_C SMUL_C ZERO_PRI ZERO_ALT ZERO
    ZERO_S SIGN_PRI SIGN_ALT EQ NEQ LESS LEQ GRTR GEQ SLESS SLEQ SGRTR SGEQ EQ_C_PRI EQ_C_ALT INC_PRI
    INC_ALT INC INC_S INC_I DEC_PRI DEC_ALT DEC DEC_S DEC_I MOVS CMPS FILL HALT BOUNDS SYSREQ_PRI
    SYSREQ_C FILE LINE SYMBOL SRANGE JUMP_PRI SWITCH CASETBL SWAP_PRI SWAP_ALT PUSHADDR);
my %op; $op{ $opnames[$_] } = $_ for 0 .. $#opnames;
my %oneparam = map { $op{$_} => 1 } qw(LOAD_PRI LOAD_ALT LOAD_S_PRI LOAD_S_ALT LREF_PRI LREF_ALT
    LREF_S_PRI LREF_S_ALT LODB_I CONST_PRI CONST_ALT ADDR_PRI ADDR_ALT STOR_PRI STOR_ALT STOR_S_PRI
    STOR_S_ALT SREF_PRI SREF_ALT SREF_S_PRI SREF_S_ALT STRB_I LIDX_B IDXADDR_B ALIGN_PRI ALIGN_ALT
    LCTRL SCTRL PUSH_R PUSH_C PUSH PUSH_S STACK HEAP JREL SHL_C_PRI SHL_C_ALT SHR_C_PRI SHR_C_ALT
    ADD_C SMUL_C ZERO ZERO_S EQ_C_PRI EQ_C_ALT INC INC_S DEC DEC_S MOVS CMPS FILL HALT BOUNDS
    SYSREQ_C PUSHADDR CALL JUMP JZER JNZ JEQ JNEQ JLESS JLEQ JGRTR JGEQ JSLESS JSLEQ JSGRTR JSGEQ
    SWITCH);

# compact encoding: 7 bits a byte, continuation in bit 7, sign in bit 6 of the first byte
sub expand {
    my ($bytes) = @_;
    my @cells;
    my $n = length($bytes);
    my $i = 0;
    while ($i < $n) {
        my $b = ord(substr($bytes, $i, 1));
        my $c = ($b & 0x40) ? -1 : 0;
        while (1) {
            $b = ord(substr($bytes, $i++, 1));
            $c = (($c << 7) | ($b & 0x7f)) & 0xffffffff;
            last unless ($b & 0x80) && $i < $n;
        }
        push @cells, $c;
    }
    return \@cells;
}

# The arguments of the call whose PUSH.C <bytes> is the last entry of $hist,
# first argument first. Walking back from there, the first push met is the
# first argument; a nested native call in between is skipped by the size of
# its STACK clean-up. Best effort - it describes, it doesn't evaluate.
sub call_args {
    my ($hist, $nargs, $data) = @_;
    my @args;
    my $skip = 0;
    for (my $i = $#$hist - 1; $i >= 0 && @args < $nargs; $i--) {
        my ($o, $a) = @{ $hist->[$i] };
        if ($o == $op{STACK}) {
            $skip += $a if $a > 0 && $a < 0x80000000;
            next;
        }
        my $isPush = ($o == $op{PUSH_C} || $o == $op{PUSH} || $o == $op{PUSH_S} || $o == $op{PUSH_R} ||
                      $o == $op{PUSH_PRI} || $o == $op{PUSH_ALT} || $o == $op{PUSHADDR});
        next unless $isPush;
        if ($skip > 0) {
            $skip -= 4;
            next;
        }
        my $v;
        if ($o == $op{PUSH_C}) {
            my $s = cell_string($data, $a);
            $v = defined($s) ? "\"$s\"" : ($a >= 0x80000000 ? $a - 4294967296 : $a);
        } elsif ($o == $op{PUSH})     { $v = "g$a"; }
        elsif ($o == $op{PUSH_S})     { $v = "l" . ($a >= 0x80000000 ? $a - 4294967296 : $a); }
        elsif ($o == $op{PUSHADDR})   { $v = "&l" . ($a >= 0x80000000 ? $a - 4294967296 : $a); }
        else                          { $v = "<computed>"; }
        push @args, $v;
    }
    return @args;
}

# a string at data address $addr (one character per cell), or undef
sub cell_string {
    my ($data, $addr) = @_;
    return undef if $addr <= 0 || $addr % 4 || $addr / 4 >= scalar @$data;
    my $s = "";
    for (my $i = $addr / 4; $i < scalar @$data; $i++) {
        my $c = $data->[$i];
        last if $c == 0;
        return undef if $c < 32 || $c > 126 || length($s) > 60;
        $s .= chr($c);
    }
    return length($s) >= 2 ? $s : undef;
}

my (%missing, %argcounts, %flagsSeen);
my $nScripts = 0;
my $nCalls = 0;

# walk the whole directory: names are 20 bytes, followed by offset/size
my $pos = 0;
while ($pos + 32 <= length($d)) {
    my $name = substr($d, $pos, 20);
    if ($name =~ /^([A-Za-z0-9_\-.\$]+)\0/) {
        my $file = $1;
        my ($off, $size) = unpack("V2", substr($d, $pos + 20, 8));
        if ($file =~ /\.sma$/i && $off > 0 && $size > 56 && $off + $size <= length($d)) {
            my $amx = substr($d, $off, $size);
            my ($hsize, $magic, $fver, $aver, $flags, $defsize, $cod, $dat, $hea) = unpack("VvCCvvVVV", $amx);
            if ($magic == 0xf1e0 || $magic == 0xf1e1 || $magic == 0xf1e2) {
                $nScripts++;
                $flagsSeen{$flags}++;
                my $num_natives = unpack("v", substr($amx, 38, 2));
                my $natives = unpack("V", substr($amx, 40, 4));
                my @natname;
                for my $i (0 .. $num_natives - 1) {
                    my $stub = $natives + $i * 24;
                    last if $stub + 24 > length($amx);
                    my $nm = substr($amx, $stub + 4, 20);
                    $nm =~ s/\0.*$//s;
                    $natname[$i] = $nm;
                    next unless length $nm;
                    $missing{$nm}{$file} = 1 unless $registered{$nm};
                }

                # the code, as cells
                my $cells;
                if ($flags & 0x04) {
                    $cells = expand(substr($amx, $cod, $hsize - $cod));
                } else {
                    $cells = [ unpack("V*", substr($amx, $cod, $dat - $cod)) ];
                }
                my $ncode = int(($dat - $cod) / 4);
                $ncode = scalar @$cells if $ncode > scalar @$cells;

                # the data section, one cell per character for strings (--calls only)
                my @datacells;
                if (defined $callsOf) {
                    if ($flags & 0x04) {
                        @datacells = @{$cells}[ $ncode .. $#$cells ];
                    } else {
                        @datacells = unpack("V*", substr($amx, $dat, $hea - $dat));
                    }
                }
                my @hist;   # [op, arg] of the instructions so far (--calls only)

                my ($prevop, $prevarg) = (-1, 0);
                my $cip = 0;
                while ($cip < $ncode) {
                    my $o = $cells->[$cip++];
                    last if $o <= 0 || $o >= scalar @opnames;
                    my $arg = 0;
                    if ($oneparam{$o}) {
                        $arg = $cells->[$cip++];
                    } elsif ($o == $op{FILE}) {
                        my $num = $cells->[$cip];
                        $cip += 2 + int(($num - 4) / 4);
                    } elsif ($o == $op{LINE} || $o == $op{SRANGE}) {
                        $cip += 2;
                    } elsif ($o == $op{SYMBOL}) {
                        my $num = $cells->[$cip];
                        $cip += 3 + int(($num - 8) / 4);
                    } elsif ($o == $op{CASETBL}) {
                        my $num = $cells->[$cip];
                        $cip += 1 + (2 * $num + 1);
                    }

                    if ($o == $op{SYSREQ_C} && $prevop == $op{PUSH_C}) {
                        my $nm = $natname[$arg];
                        if (defined $nm) {
                            $argcounts{$nm}{ int($prevarg / 4) }{$file} = 1;
                            $nCalls++;
                            if (defined($callsOf) && lc($nm) eq lc($callsOf)) {
                                print "$file: $nm(", join(", ", call_args(\@hist, int($prevarg / 4), \@datacells)), ")\n";
                            }
                        }
                    }
                    if (defined $callsOf) {
                        push @hist, [ $o, $arg ] unless $o == $op{LINE} || $o == $op{FILE} || $o == $op{SYMBOL} || $o == $op{SRANGE};
                        shift @hist if @hist > 200;
                    }
                    ($prevop, $prevarg) = ($o, $arg);
                }
            }
        }
    }
    $pos += 4;
}

printf("%d scripts (code flags: %s), %d native calls decoded\n", $nScripts,
       join(", ", map { sprintf("0x%x x%d", $_, $flagsSeen{$_}) } sort keys %flagsSeen), $nCalls);

sub where {
    my ($h) = @_;
    my @files = sort keys %$h;
    my $shown = join(", ", @files[0 .. ($#files > 3 ? 3 : $#files)]);
    $shown .= sprintf(" +%d more", @files - 4) if @files > 4;
    return $shown;
}

# ---- 1. unregistered ----------------------------------------------------------
if (%missing) {
    print "\nNOT REGISTERED (a script calling one of these crashed in amx_Callback):\n";
    for my $nm (sort keys %missing) {
        printf("  %-28s %s\n", $nm, where($missing{$nm}));
    }
} else {
    print "\nevery native the scripts use is registered\n";
}

# ---- 2. and 3. argument counts ------------------------------------------------
my (@wrong, @short);
for my $nm (sort keys %argcounts) {
    my $impl = $registered{$nm} or next;
    (my $short = $impl) =~ s/.*:://;
    my $info = $funcinfo{$short} or next;
    for my $n (sort { $a <=> $b } keys %{ $argcounts{$nm} }) {
        if (defined $info->{check}) {
            next if $n == $info->{check};
            push @wrong, sprintf("  %-28s scripts pass %d, source expects %d%s   %s\n", $nm, $n, $info->{check},
                                 $n < $info->{check} ? "  <-- reads past the arguments" : "",
                                 where($argcounts{$nm}{$n}));
        } elsif (!$info->{variadic} && $n < $info->{maxidx}) {
            push @short, sprintf("  %-28s scripts pass %d, source reads up to aParams[%d]   %s\n",
                                 $nm, $n, $info->{maxidx}, where($argcounts{$nm}{$n}));
        }
    }
}
print "\nARGUMENT COUNT DIFFERS FROM SCRIPT_CHECK_NUM_PARAMS:\n", (@wrong ? @wrong : "  none\n");
print "\nNO COUNT CHECK, AND A CALL PASSES FEWER THAN THE NATIVE READS:\n", (@short ? @short : "  none\n");

if ($verbose) {
    print "\nALL CALLS:\n";
    for my $nm (sort keys %argcounts) {
        printf("  %-28s %s\n", $nm, join(" ", map { "$_ args" } sort { $a <=> $b } keys %{ $argcounts{$nm} }));
    }
}
