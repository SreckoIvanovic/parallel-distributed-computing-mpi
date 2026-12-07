#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define READ_CHUNK (16L * 1024 * 1024)
#define TAG_LEN  1
#define TAG_DATA 2

static long f1(const char *s, long n)
{
    long best = 0, cur = 0;
    for (long k = 0; k < n; k++) {
        if (s[k] == ' ' || s[k] == '\t') {
            if (cur > best) best = cur;
            cur = 0;
        } else {
            cur++;
        }
    }
    return cur > best ? cur : best;
}

static long f2(const char *s, long n)
{
    long cnt = 0;
    for (long k = 0; k < n; k++) {
        switch (s[k]) {
        case 'a': case 'e': case 'i': case 'o': case 'u':
        case 'A': case 'E': case 'I': case 'O': case 'U':
            cnt++;
        }
    }
    return cnt;
}

static long f3(const char *s, long n)
{
    long cnt = 0;
    for (long k = 0; k < n; k++)
        if (s[k] == ' ') cnt++;
    return cnt;
}

static void obdelaj_blok(const char *blok, long len, long long sum[3])
{
    long start = 0;
    for (long k = 0; k <= len; k++) {
        if (k == len || blok[k] == '\n') {
            if (k < len || k > start) {
                long m = k - start;
                while (m > 0 && blok[start + m - 1] == '\r') m--;
                sum[0] += f1(blok + start, m);
                sum[1] += f2(blok + start, m);
                sum[2] += f3(blok + start, m);
            }
            start = k + 1;
        }
    }
}

typedef struct {
    char *blok; long bcap, blen, blines;
    long long total_lines;
    long nblocks, lines_per_block;
    int next, size;
} Master;

static void dodaj_vrstico(Master *M, const char *line, long llen)
{
    if (M->blen + llen > M->bcap) {
        while (M->blen + llen > M->bcap) M->bcap *= 2;
        M->blok = realloc(M->blok, M->bcap);
        if (!M->blok) { fprintf(stderr, "Napaka: premalo pomnilnika.\n"); MPI_Abort(MPI_COMM_WORLD, 1); }
    }
    memcpy(M->blok + M->blen, line, llen);
    M->blen += llen;
    M->blines++;
    M->total_lines++;

    if (M->blines == M->lines_per_block) {
        MPI_Send(&M->blen, 1, MPI_LONG, M->next, TAG_LEN, MPI_COMM_WORLD);
        MPI_Send(M->blok, (int)M->blen, MPI_CHAR, M->next, TAG_DATA, MPI_COMM_WORLD);
        M->nblocks++;
        M->next = M->next % (M->size - 1) + 1;
        M->blen = 0; M->blines = 0;
    }
}

int main(int argc, char **argv)
{
    int rank, size;
    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    if (size < 2) {
        if (rank == 0)
            fprintf(stderr, "Napaka: program je treba zagnati z vsaj 2 procesoma (mpirun -np 2 ...).\n");
        MPI_Finalize();
        return 1;
    }

    long lines_per_block = 2;
    if (argc > 3) {
        if (rank == 0)
            fprintf(stderr, "Napaka: prevec argumentov. Uporaba: mpirun -np P ./mpi_vaja2 [datoteka] [vrstic_na_blok]\n");
        MPI_Finalize();
        return 1;
    }
    if (argc > 2) {
        lines_per_block = atol(argv[2]);
        if (lines_per_block < 1) {
            if (rank == 0)
                fprintf(stderr, "Napaka: vrstic na blok mora biti vsaj 1.\n");
            MPI_Finalize();
            return 1;
        }
    }

    long long local_sum[3] = { 0, 0, 0 };

    MPI_Barrier(MPI_COMM_WORLD);
    double t_start = MPI_Wtime();

    if (rank == 0) {
        FILE *in = NULL;
        int ok = 1;
        if (argc > 1 && strcmp(argv[1], "-") != 0) {
            in = fopen(argv[1], "rb");
            if (!in) {
                fprintf(stderr, "Napaka: ne morem odpreti datoteke '%s'.\n", argv[1]);
                ok = 0;
            }
        } else {
            in = stdin;
        }
        MPI_Bcast(&ok, 1, MPI_INT, 0, MPI_COMM_WORLD);
        if (!ok) { MPI_Finalize(); return 1; }

        char *rbuf = malloc(READ_CHUNK);
        Master M = { malloc(1 << 16), 1 << 16, 0, 0, 0, 0, lines_per_block, 1, size };
        if (!rbuf || !M.blok) {
            fprintf(stderr, "Napaka: premalo pomnilnika.\n");
            MPI_Abort(MPI_COMM_WORLD, 1);
        }

        long carry = 0;
        for (;;) {
            long got = (long)fread(rbuf + carry, 1, READ_CHUNK - carry, in);
            if (ferror(in)) {
                fprintf(stderr, "Napaka: branje vhoda ni uspelo (je to mapa namesto datoteke?).\n");
                MPI_Abort(MPI_COMM_WORLD, 1);
            }
            long avail = carry + got;
            int eof = (got == 0);

            long ls = 0;
            for (long k = 0; k < avail; k++)
                if (rbuf[k] == '\n') {
                    dodaj_vrstico(&M, rbuf + ls, k - ls + 1);
                    ls = k + 1;
                }

            long tail = avail - ls;
            if (eof) {
                if (tail > 0) dodaj_vrstico(&M, rbuf + ls, tail);
                break;
            }
            if (tail > 0) memmove(rbuf, rbuf + ls, tail);
            carry = tail;
        }

        if (M.blines > 0) {
            MPI_Send(&M.blen, 1, MPI_LONG, M.next, TAG_LEN, MPI_COMM_WORLD);
            MPI_Send(M.blok, (int)M.blen, MPI_CHAR, M.next, TAG_DATA, MPI_COMM_WORLD);
            M.nblocks++;
        }

        long stop = -1;
        for (int w = 1; w < size; w++)
            MPI_Send(&stop, 1, MPI_LONG, w, TAG_LEN, MPI_COMM_WORLD);

        if (M.total_lines == 0)
            fprintf(stderr, "Napaka: vhod je prazen.\n");

        free(rbuf); free(M.blok);
        if (in != stdin) fclose(in);

        long long global_sum[3];
        MPI_Reduce(local_sum, global_sum, 3, MPI_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);
        double t_total = MPI_Wtime() - t_start;

        if (M.total_lines > 0) {
            printf("Procesov:        %d (1 gospodar + %d delavcev)\n", size, size - 1);
            printf("Vrstic na blok:  %ld\n", lines_per_block);
            printf("Blokov:          %ld\n", M.nblocks);
            printf("Vrstic:          %lld\n", M.total_lines);
            printf("Vsota f1:        %lld\n", global_sum[0]);
            printf("Vsota f2:        %lld\n", global_sum[1]);
            printf("Vsota f3:        %lld\n", global_sum[2]);
            printf("SKUPNA VSOTA f1 + f2 + f3 = %lld\n",
                   global_sum[0] + global_sum[1] + global_sum[2]);
            printf("Cas izvajanja:   %.3f s\n", t_total);
        }
    } else {
        int ok = 1;
        MPI_Bcast(&ok, 1, MPI_INT, 0, MPI_COMM_WORLD);
        if (!ok) { MPI_Finalize(); return 1; }

        long cap = 1 << 16;
        char *blok = malloc(cap);
        if (!blok) { fprintf(stderr, "Napaka: premalo pomnilnika.\n"); MPI_Abort(MPI_COMM_WORLD, 1); }

        for (;;) {
            long len;
            MPI_Recv(&len, 1, MPI_LONG, 0, TAG_LEN, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            if (len < 0) break;
            if (len > cap) {
                while (len > cap) cap *= 2;
                blok = realloc(blok, cap);
                if (!blok) { fprintf(stderr, "Napaka: premalo pomnilnika.\n"); MPI_Abort(MPI_COMM_WORLD, 1); }
            }
            MPI_Recv(blok, (int)len, MPI_CHAR, 0, TAG_DATA, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            obdelaj_blok(blok, len, local_sum);
        }

        free(blok);
        long long global_sum[3];
        MPI_Reduce(local_sum, global_sum, 3, MPI_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);
    }

    MPI_Finalize();
    return 0;
}
