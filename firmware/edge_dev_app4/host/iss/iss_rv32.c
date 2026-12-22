// iss_rv32: simulator instruksi RV32IMAC minimal untuk MENAKSIR beban CPU pipeline di ESP32-C6 (RV32IMAC tanpa FPU,
// jadi float = soft-float libgcc/newlib, sama seperti di chip). Menghitung instruksi, bukan siklus; siklus ditaksir
// dengan CPI (lihat README). Bukan pengganti pengukuran di board.
//
//   iss_rv32 <program.elf> <blob.bin> <param0> <param1>
// Memori: RAM 0x40000000..+16 MB (ELF dimuat di sini), blob di 0x40800000, parameter di 0x407FFF00.
// Penanda: store word ke 0x30000000 -> catat (nilai, jumlah instruksi). ecall a7=93 -> selesai.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x40000000u
#define RAM_SIZE (16u << 20)
#define BLOB_ADDR 0x40800000u
#define PARAM_ADDR 0x407FFF00u
#define MARK_ADDR 0x30000000u

static uint8_t *ram;
static uint32_t x[32], pc;
static uint64_t icount, n_div, n_mul, n_load, n_store, n_branch_taken, n_jump;

#define NST 16
static uint64_t st_acc[NST], st_begin[NST], st_calls[NST];
static uint64_t upd_begin, upd_acc, upd_n, upd_max;

static void die(const char *m) { fprintf(stderr, "ISS: %s (pc=%08x, icount=%llu)\n", m, pc, (unsigned long long)icount); exit(1); }

static inline uint8_t *at(uint32_t a, int n) {
    if (a < RAM_BASE || a + n > RAM_BASE + RAM_SIZE) { fprintf(stderr, "alamat %08x\n", a); die("akses memori di luar RAM"); }
    return ram + (a - RAM_BASE);
}
static inline uint32_t ld(uint32_t a, int n) { uint32_t v = 0; memcpy(&v, at(a, n), n); return v; }

static void mark(uint32_t v) {
    uint32_t kind = v & 0xF00, id = v & 0xFF;
    if (kind == 0x100 && id < NST) st_begin[id] = icount;
    else if (kind == 0x200 && id < NST) { st_acc[id] += icount - st_begin[id]; st_calls[id]++; }
    else if (v == 0x300) upd_begin = icount;
    else if (v == 0x400) { uint64_t d = icount - upd_begin; upd_acc += d; upd_n++; if (d > upd_max) upd_max = d; }
}

static inline void st(uint32_t a, uint32_t v, int n) {
    if (a == MARK_ADDR) { mark(v); return; }
    memcpy(at(a, n), &v, n);
}

static void load_elf(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) die("ELF tidak bisa dibuka");
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(sz);
    if (fread(b, 1, sz, f) != (size_t)sz) die("baca ELF");
    fclose(f);
    if (memcmp(b, "\x7f" "ELF", 4) || b[4] != 1) die("bukan ELF32");
    uint32_t entry, phoff; uint16_t phentsize, phnum;
    memcpy(&entry, b + 24, 4); memcpy(&phoff, b + 28, 4); memcpy(&phentsize, b + 42, 2); memcpy(&phnum, b + 44, 2);
    for (int i = 0; i < phnum; i++) {
        uint8_t *ph = b + phoff + i * phentsize;
        uint32_t type, off, vaddr, filesz, memsz;
        memcpy(&type, ph, 4); memcpy(&off, ph + 4, 4); memcpy(&vaddr, ph + 8, 4);
        memcpy(&filesz, ph + 16, 4); memcpy(&memsz, ph + 20, 4);
        if (type != 1) continue;
        memcpy(at(vaddr, memsz), b + off, filesz);
    }
    pc = entry;
    free(b);
}

static inline int32_t sx(uint32_t v, int bits) { return (int32_t)(v << (32 - bits)) >> (32 - bits); }
#define BITS(v, hi, lo) (((v) >> (lo)) & ((1u << ((hi) - (lo) + 1)) - 1))

static void exec32(uint32_t in) {
    uint32_t op = in & 0x7f, rd = BITS(in, 11, 7), f3 = BITS(in, 14, 12), rs1 = BITS(in, 19, 15), rs2 = BITS(in, 24, 20),
             f7 = BITS(in, 31, 25);
    uint32_t a = x[rs1], b = x[rs2], npc = pc + 4, r = 0;
    int wr = 1;
    switch (op) {
    case 0x37: r = in & 0xfffff000u; break;
    case 0x17: r = pc + (in & 0xfffff000u); break;
    case 0x6f: {
        int32_t imm = (BITS(in, 31, 31) << 20) | (BITS(in, 19, 12) << 12) | (BITS(in, 20, 20) << 11) | (BITS(in, 30, 21) << 1);
        r = pc + 4; npc = pc + sx(imm, 21); n_jump++; break;
    }
    case 0x67: r = pc + 4; npc = (a + sx(in >> 20, 12)) & ~1u; n_jump++; break;
    case 0x63: {
        int32_t imm = (BITS(in, 31, 31) << 12) | (BITS(in, 7, 7) << 11) | (BITS(in, 30, 25) << 5) | (BITS(in, 11, 8) << 1);
        int t = 0;
        switch (f3) {
        case 0: t = a == b; break; case 1: t = a != b; break;
        case 4: t = (int32_t)a < (int32_t)b; break; case 5: t = (int32_t)a >= (int32_t)b; break;
        case 6: t = a < b; break; case 7: t = a >= b; break; default: die("branch");
        }
        if (t) { npc = pc + sx(imm, 13); n_branch_taken++; }
        wr = 0; break;
    }
    case 0x03: {
        uint32_t ad = a + sx(in >> 20, 12); n_load++;
        switch (f3) {
        case 0: r = sx(ld(ad, 1), 8); break; case 1: r = sx(ld(ad, 2), 16); break; case 2: r = ld(ad, 4); break;
        case 4: r = ld(ad, 1); break; case 5: r = ld(ad, 2); break; default: die("load");
        }
        break;
    }
    case 0x23: {
        int32_t imm = (BITS(in, 31, 25) << 5) | BITS(in, 11, 7);
        uint32_t ad = a + sx(imm, 12); n_store++;
        st(ad, b, f3 == 0 ? 1 : f3 == 1 ? 2 : 4);
        wr = 0; break;
    }
    case 0x13: {
        int32_t imm = sx(in >> 20, 12);
        switch (f3) {
        case 0: r = a + imm; break; case 2: r = (int32_t)a < imm; break; case 3: r = a < (uint32_t)imm; break;
        case 4: r = a ^ imm; break; case 6: r = a | imm; break; case 7: r = a & imm; break;
        case 1: r = a << (rs2 & 31); break;
        case 5: r = (f7 & 0x20) ? (uint32_t)((int32_t)a >> (rs2 & 31)) : a >> (rs2 & 31); break;
        }
        break;
    }
    case 0x33:
        if (f7 == 1) {
            if (f3 < 4) n_mul++; else n_div++;
            switch (f3) {
            case 0: r = a * b; break;
            case 1: r = (uint32_t)(((int64_t)(int32_t)a * (int64_t)(int32_t)b) >> 32); break;
            case 2: r = (uint32_t)(((int64_t)(int32_t)a * (int64_t)(uint64_t)b) >> 32); break;
            case 3: r = (uint32_t)(((uint64_t)a * (uint64_t)b) >> 32); break;
            case 4: r = b == 0 ? 0xffffffffu : ((int32_t)a == INT32_MIN && (int32_t)b == -1) ? a : (uint32_t)((int32_t)a / (int32_t)b); break;
            case 5: r = b == 0 ? 0xffffffffu : a / b; break;
            case 6: r = b == 0 ? a : ((int32_t)a == INT32_MIN && (int32_t)b == -1) ? 0 : (uint32_t)((int32_t)a % (int32_t)b); break;
            case 7: r = b == 0 ? a : a % b; break;
            }
        } else {
            switch (f3) {
            case 0: r = (f7 & 0x20) ? a - b : a + b; break;
            case 1: r = a << (b & 31); break;
            case 2: r = (int32_t)a < (int32_t)b; break;
            case 3: r = a < b; break;
            case 4: r = a ^ b; break;
            case 5: r = (f7 & 0x20) ? (uint32_t)((int32_t)a >> (b & 31)) : a >> (b & 31); break;
            case 6: r = a | b; break;
            case 7: r = a & b; break;
            }
        }
        break;
    case 0x0f: wr = 0; break;                                    // fence
    case 0x73:
        if (in == 0x00000073) {                                  // ecall
            if (x[17] == 93) { pc = 0; return; }
            die("ecall tidak dikenal");
        }
        if (f3 == 0) { wr = 0; break; }                          // ebreak/wfi -> abaikan
        r = 0; break;                                            // csr* -> baca 0
    case 0x2f: {                                                 // AMO (jarang, tanpa thread)
        uint32_t f5 = f7 >> 2, old = ld(a, 4);
        r = old;
        if (f5 == 2) break;                                      // lr.w
        if (f5 == 3) { st(a, b, 4); r = 0; break; }              // sc.w berhasil
        uint32_t nv = old;
        switch (f5) {
        case 1: nv = b; break; case 0: nv = old + b; break; case 4: nv = old ^ b; break;
        case 12: nv = old & b; break; case 8: nv = old | b; break; default: die("amo");
        }
        st(a, nv, 4); break;
    }
    default: die("opcode 32-bit tidak didukung");
    }
    if (wr && rd) x[rd] = r;
    pc = npc;
}

#define CR(v) (8 + ((v) & 7))
static void exec16(uint32_t in) {
    uint32_t q = in & 3, f3 = BITS(in, 15, 13), npc = pc + 2;
    if (q == 0) {
        uint32_t rd_ = CR(BITS(in, 4, 2)), rs1_ = CR(BITS(in, 9, 7));
        if (f3 == 0) {                                           // c.addi4spn
            uint32_t imm = (BITS(in, 10, 7) << 6) | (BITS(in, 12, 11) << 4) | (BITS(in, 5, 5) << 3) | (BITS(in, 6, 6) << 2);
            if (!imm) die("c.addi4spn 0");
            x[rd_] = x[2] + imm;
        } else if (f3 == 2) {                                    // c.lw
            uint32_t imm = (BITS(in, 5, 5) << 6) | (BITS(in, 12, 10) << 3) | (BITS(in, 6, 6) << 2);
            x[rd_] = ld(x[rs1_] + imm, 4); n_load++;
        } else if (f3 == 6) {                                    // c.sw
            uint32_t imm = (BITS(in, 5, 5) << 6) | (BITS(in, 12, 10) << 3) | (BITS(in, 6, 6) << 2);
            st(x[rs1_] + imm, x[rd_], 4); n_store++;
        } else die("C Q0");
    } else if (q == 1) {
        uint32_t rd = BITS(in, 11, 7);
        int32_t imm6 = sx((BITS(in, 12, 12) << 5) | BITS(in, 6, 2), 6);
        switch (f3) {
        case 0: if (rd) x[rd] += imm6; break;                    // c.addi / c.nop
        case 1: case 5: {                                        // c.jal / c.j
            int32_t imm = (BITS(in, 12, 12) << 11) | (BITS(in, 8, 8) << 10) | (BITS(in, 10, 9) << 8) | (BITS(in, 6, 6) << 7) |
                          (BITS(in, 7, 7) << 6) | (BITS(in, 2, 2) << 5) | (BITS(in, 11, 11) << 4) | (BITS(in, 5, 3) << 1);
            if (f3 == 1) x[1] = pc + 2;
            npc = pc + sx(imm, 12); n_jump++; break;
        }
        case 2: if (rd) x[rd] = imm6; break;                     // c.li
        case 3:
            if (rd == 2) {                                       // c.addi16sp
                int32_t imm = (BITS(in, 12, 12) << 9) | (BITS(in, 4, 3) << 7) | (BITS(in, 5, 5) << 6) | (BITS(in, 2, 2) << 5) | (BITS(in, 6, 6) << 4);
                x[2] += sx(imm, 10);
            } else if (rd) x[rd] = (uint32_t)(imm6 << 12);       // c.lui
            break;
        case 4: {
            uint32_t r = CR(BITS(in, 9, 7)), f2 = BITS(in, 11, 10), sh = (BITS(in, 12, 12) << 5) | BITS(in, 6, 2);
            if (f2 == 0) x[r] >>= sh;
            else if (f2 == 1) x[r] = (uint32_t)((int32_t)x[r] >> sh);
            else if (f2 == 2) x[r] &= imm6;
            else {
                uint32_t r2 = CR(BITS(in, 4, 2)), op = BITS(in, 6, 5);
                if (BITS(in, 12, 12)) die("C misc rv64");
                if (op == 0) x[r] -= x[r2]; else if (op == 1) x[r] ^= x[r2]; else if (op == 2) x[r] |= x[r2]; else x[r] &= x[r2];
            }
            break;
        }
        case 6: case 7: {                                        // c.beqz / c.bnez
            uint32_t r = CR(BITS(in, 9, 7));
            int32_t imm = (BITS(in, 12, 12) << 8) | (BITS(in, 6, 5) << 6) | (BITS(in, 2, 2) << 5) | (BITS(in, 11, 10) << 3) | (BITS(in, 4, 3) << 1);
            int t = (f3 == 6) ? x[r] == 0 : x[r] != 0;
            if (t) { npc = pc + sx(imm, 9); n_branch_taken++; }
            break;
        }
        }
    } else if (q == 2) {
        uint32_t rd = BITS(in, 11, 7), rs2 = BITS(in, 6, 2);
        switch (f3) {
        case 0: if (rd) x[rd] <<= ((BITS(in, 12, 12) << 5) | rs2); break;      // c.slli
        case 2: {                                                              // c.lwsp
            uint32_t imm = (BITS(in, 3, 2) << 6) | (BITS(in, 12, 12) << 5) | (BITS(in, 6, 4) << 2);
            if (rd) x[rd] = ld(x[2] + imm, 4); n_load++; break;
        }
        case 4:
            if (!BITS(in, 12, 12)) {
                if (rs2 == 0) { npc = x[rd] & ~1u; n_jump++; }                // c.jr
                else if (rd) x[rd] = x[rs2];                                    // c.mv
            } else {
                if (rd == 0 && rs2 == 0) { /* c.ebreak */ }
                else if (rs2 == 0) { uint32_t t = x[rd] & ~1u; x[1] = pc + 2; npc = t; n_jump++; }  // c.jalr
                else if (rd) x[rd] += x[rs2];                                   // c.add
            }
            break;
        case 6: {                                                              // c.swsp
            uint32_t imm = (BITS(in, 8, 7) << 6) | (BITS(in, 12, 9) << 2);
            st(x[2] + imm, x[rs2], 4); n_store++; break;
        }
        default: die("C Q2");
        }
    }
    pc = npc;
}

int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "pakai: iss_rv32 <elf> <blob> <param0> <param1>\n"); return 2; }
    ram = calloc(1, RAM_SIZE);
    load_elf(argv[1]);
    FILE *f = fopen(argv[2], "rb");
    if (!f) die("blob");
    size_t nb = fread(at(BLOB_ADDR, 1), 1, RAM_BASE + RAM_SIZE - BLOB_ADDR, f);
    fclose(f);
    (void)nb;
    uint32_t p0 = (uint32_t)atoi(argv[3]), p1 = (uint32_t)atoi(argv[4]);
    memcpy(at(PARAM_ADDR, 4), &p0, 4);
    memcpy(at(PARAM_ADDR + 4, 4), &p1, 4);
    x[2] = PARAM_ADDR - 16;
    while (pc) {
        uint32_t in = ld(pc, 2);
        icount++;
        if ((in & 3) == 3) { in = ld(pc, 4); exec32(in); }
        else exec16(in);
        x[0] = 0;
    }
    const char *nm[] = {"fase (atan2+unwrap+interp)", "napas (HP+Hilbert+LS)", "band jantung", "PCA",
                        "spektrum (FFT+median)", "Viterbi"};
    printf("instruksi total %llu | mul %llu div %llu load %llu store %llu branch-taken %llu jump %llu\n",
           (unsigned long long)icount, (unsigned long long)n_mul, (unsigned long long)n_div, (unsigned long long)n_load,
           (unsigned long long)n_store, (unsigned long long)n_branch_taken, (unsigned long long)n_jump);
    printf("update: %llu kali, rata %.2f juta instruksi, maks %.2f juta\n", (unsigned long long)upd_n,
           upd_n ? upd_acc / 1e6 / upd_n : 0.0, upd_max / 1e6);
    for (int i = 0; i < 6; i++)
        if (st_calls[i])
            printf("  tahap %-28s %6llu panggilan, total %9.2f juta instruksi, per update %8.3f juta\n", nm[i],
                   (unsigned long long)st_calls[i], st_acc[i] / 1e6, upd_n ? st_acc[i] / 1e6 / upd_n : 0.0);
    return 0;
}
