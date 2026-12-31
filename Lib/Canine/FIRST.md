# Easy first candidates

Small Fang2 modules to rewrite early, before taking on anything hard. The maths
went first after all, because it held most of the assembly in the way of 64-bit;
[`STATUS.md`](../../docs/STATUS.md) lists what has moved. The rules for
a swap, and the longer candidate list, are in [`docs/PORT_PLAN.md`](../../docs/PORT_PLAN.md).

Everything here comes from reading the source. Nothing has been compiled or run.
Paths are relative to `Lib/Fang2/`.

| Order | Module | Lines | Used by | Why it's worth doing | Blocks x64? |
|---|---|---|---|---|---|
| 1 | [CPU detection](#1-cpu-detection) | 871 | 2 live checks | Mostly dead weight; 8 assembly blocks | Yes |
| 2 | [Timer](#2-timer) | 448 | Game loop, load timing, profiling | Windows-only; 2 assembly blocks | Yes |
| 3 | [Aligned pool](#3-aligned-pool) | 274 | 1 class | Cuts pointers to 32 bits | At run time |
| 4 | [Random numbers](#4-random-numbers) | 268 | All of the game, through `fmath.h` | Easiest to prove correct | No |
| 5 | [System info](#5-system-info) | 335 | 3 calls | Windows-only; mostly unused | No |

What makes these easy: few callers, no retail data formats, no rendering, and
behaviour that can be checked without playing the game.

## 1. CPU detection

`fcpu.h`, `dx/fdx8cpu.cpp`

- **Today:** identifies an 8086, 286, 386 or 486 with inline assembly, decodes
  Pentium-era cache descriptors, and measures the CPU clock by raising the
  thread to time-critical priority and spinning.
- **What is really used:** `App/ma/gameloop.cpp` reads two flags at startup,
  `bSIMDTechnology` and `bSIMDSupportedByOS`. The timer's uses are in code that
  is compiled out, apart from its include. The rest only feeds a log line, or
  nothing at all: no caller reads the cache info in `FCpu_Info`.
- **Rewrite:** fill the two flags and the log line from the compiler's CPUID
  intrinsic. Every x64 CPU has SSE2, so there both flags are simply true.
- **Keep:** the `FCpu_IntelInfo` and `FCpu_Info` globals and their structs, and
  the startup and shutdown functions. Unused fields can stay zero until the
  pivot.
- **Check:** the game gets past the startup test, and the log names the CPU.

## 2. Timer

`ftimer.h`, `dx/fdx8timer.cpp`

Do this after CPU detection, because it includes `fcpu.h`.

- **Today:** uses the Windows performance counter, and corrects it against
  `GetTickCount` when the two drift more than 50 ms apart. The two assembly
  functions belong to an older method that is switched off, but they are still
  compiled, so they stop an x64 build.
- **Smallest fix:** delete those two functions. That is enough for 64-bit. The
  reason to go further is portability: the module needs `windows.h`.
- **Rewrite:** one monotonic clock, such as `std::chrono::steady_clock`.
- **Trap: don't switch the tick unit to nanoseconds.** `CFTimer` compares only
  the low 32 bits of the tick count. At a typical 10 MHz that wraps every 429
  seconds; at 1 GHz it would wrap every 4.3 seconds. metal-arms-pc already had
  one bug of this kind, which made the FPS readout 23 times too low. Keep about
  10 MHz, or widen the comparison to 64 bits.
- **Keep:** `FTimer_nClockFrequency` and `ftimer_Clock_GetTicks()` in the same
  unit. The fixed 60 Hz tick in `dx/fdx8loop.cpp` divides one by the other.
- **Decide:** whether to drop the `GetTickCount` correction. It looks like a
  workaround for unreliable counters on old hardware.
- **Check:** the game runs at the right speed, the FPS readout is sane, and a
  timer left running for over 429 seconds still reads correctly.

## 3. Aligned pool

`falignedPool.h`, `falignedpool.cpp`

- **Today:** a fixed pool that tracks free slots in a bitmap. The engine makes
  one, of 256 slots, and only `App/ma/FXMeshBuild` uses it.
- **64-bit problem:** `GetElement()` adds an offset to `(u32)m_paElements`, which
  cuts the address to 32 bits. It compiles with a warning, then returns a bad
  pointer.
- **Bug to fix on the way:** in `CreatePool()`, the count of unused bits is
  subtracted the wrong way round (`m_nNumElements - m_nNumBitFields * 32`). With
  256 slots it is zero, so it does no harm today. With a size that is not a
  multiple of 32 it wraps to a huge number and the next loop runs for billions
  of steps.
- **Rewrite:** normal pointer arithmetic, and `<bit>` to find a free slot
  instead of testing one bit at a time.
- **Keep:** the alignment, zeroed slots, `NULL` when full, and searching onwards
  from the last slot handed out.
- **Check:** a small test that fills, empties and refills pools of 256, 32 and
  33 slots.
- **Next one like it:** `fdatapool` has the same shape but more users (particles,
  decals, vertices). It divides by zero if asked for fewer elements than one
  block holds.

## 4. Random numbers

`fmath_rand.cpp`

- **Today:** the Mersenne Twister reference code (MT19937), seeded with fixed
  values, so every run draws the same sequence. It works in 64-bit as it is.
- **Why do it anyway:** it is the safest test of the whole process. It has no
  header of its own (it is declared in Canine's `math/fmath_random.h` and
  `math/fmath.cpp`), so there is no forwarding header to get wrong.
- **Rewrite:** fixed-width state instead of `unsigned long`, which is 8 bytes on
  64-bit Linux, and one copy of the output step instead of three.
- **Keep:** the exact sequence. `std::mt19937` uses the same algorithm, but its
  normal seeding is different and would change every random result in the game.
  Also keep the original authors' licence notice if any of their code remains.
- **Check:** the first few thousand outputs match the old code exactly.

## 5. System info

`fsysinfo.h`, `dx/fdx8sysinfo.cpp`

- **Today:** `fsysinfo_GetCapabilities()` guesses the language from the keyboard
  layout and reports fixed audio and video flags. Three places call it. Nothing
  calls the two date functions.
- **Rewrite:** separate the platform question (which language?) from the flags,
  so only that part needs a version per system.
- **Decide:** whether to keep guessing from the keyboard layout. Someone playing
  in English on a French keyboard is reported as French. Keep it for the
  drop-in swap and change it as a separate step.
- **Check:** the language and startup option screens behave as before.

## Not worth rewriting

| Module | Why |
|---|---|
| `fhash`, `ff32hash`, `fbitstream` | Built, but nothing in the game or engine uses them. Drop them from the build once CMake works |
| `flinklist` | Used in 50+ files, but its 64-bit fix is a few casts. Fix it in Fang2 |
| `fclib`, `fguid`, `fversion` | Nothing found that breaks in 64-bit |

## Leave for later

The script VM ([Pawn](../../docs/PORT_PLAN.md#pawn)), the data loaders,
movies and sound all belong in Canine too, but none of them is an easy start.
