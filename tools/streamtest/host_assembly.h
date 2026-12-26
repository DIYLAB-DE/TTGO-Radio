// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#ifndef HOST_ASSEMBLY_H
#define HOST_ASSEMBLY_H

// Replaces real/assembly.h of the Helix decoder when compiling on a PC (plain C)

typedef long long Word64;

static inline int MULSHIFT32(int x, int y)
{
    return (int)(((long long)x * y) >> 32);
}

static inline int FASTABS(int x)
{
    int s = x >> 31;
    return (x ^ s) - s;
}

static inline int CLZ(int x)
{
    return x ? __builtin_clz((unsigned)x) : 32;
}

static inline Word64 MADD64(Word64 sum, int a, int b)
{
    return sum + (Word64)a * b;
}

static inline Word64 SHL64(Word64 x, int n)
{
    return x << n;
}

static inline Word64 SAR64(Word64 x, int n)
{
    return x >> n;
}

#endif // HOST_ASSEMBLY_H
