// Dipakai saat compile untuk ISS (-include): penanda tahap ke alamat MMIO 0x30000000.
#pragma once
#define RT_MARK(v) (*(volatile unsigned int *)0x30000000u = (unsigned int)(v))
#define RT_PROF_BEGIN(st) RT_MARK(0x100 | (st))
#define RT_PROF_END(st) RT_MARK(0x200 | (st))
