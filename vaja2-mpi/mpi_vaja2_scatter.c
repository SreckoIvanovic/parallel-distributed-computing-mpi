#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    FILE *in;
    char *buf; long cap, start, end;
    int eof;
} Reader;

static int next_line(Reader *R, const char **p, long *len)
{
    for (;;) {
        for (long i = R->start; i < R->end; i++)
            if (R->buf[i] == '\n') {
                *p = R->buf + R->start;
                *len = i - R->start + 1;
                R->start = i + 1;
                return 1;
            }
        if (R->eof) {
            if (R->end > R->start) {
                *p = R->buf + R->start;
                *len = R->end - R->start;
                R->start = R->end;
                return 1;
            }
            return 0;
        }
        long rem = R->end - R->start;
        memmove(R->buf, R->buf + R->start, rem);
        R->start = 0; R->end = rem;
        if (R->end == R->cap) {
            R->cap *= 2;
            R->buf = realloc(R->buf, R->cap);
            if (!R->buf) { fprintf(stderr, "Napaka: premalo pomnilnika.\n"); MPI_Abort(MPI_COMM_WORLD, 1); }
        }
        long got = fread(R->buf + R->end, 1, R->cap - R->end, R->in);
        if (ferror(R->in)) {
            fprintf(stderr, "Napaka: branje vhoda ni uspelo (je to mapa namesto datoteke?).\n");
            MPI_Abort(MPI_COMM_WORLD, 1);
        }
        if (got == 0) R->eof = 1;
        R->end += got;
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

    long N = 2;
    if (argc > 3) {
        if (rank == 0)
            fprintf(stderr, "Napaka: prevec argumentov. Uporaba: mpirun -np P ./mpi_vaja2_scatter [datoteka] [vrstic_na_blok]\n");
        MPI_Finalize();
        return 1;
    }
    if (argc > 2) {
        N = atol(argv[2]);
        if (N < 1) {
            if (rank == 0)
                fprintf(stderr, "Napaka: vrstic na blok mora biti vsaj 1.\n");
            MPI_Finalize();
            return 1;
        }
    }

    long long local_sum[3] = { 0, 0, 0 };

    MPI_Barrier(MPI_COMM_WORLD);
    double t_start = MPI_Wtime();

    Reader R = { NULL, NULL, 0, 0, 0, 0 };
    int ok = 1;
    if (rank == 0) {
        if (argc > 1 && strcmp(argv[1], "-") != 0) {
            R.in = fopen(argv[1], "rb");
            if (!R.in) { fprintf(stderr, "Napaka: ne morem odpreti datoteke '%s'.\n", argv[1]); ok = 0; }
        } else {
            R.in = stdin;
        }
    }
    MPI_Bcast(&ok, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if (!ok) { MPI_Finalize(); return 1; }

    char **blk = NULL; long *blkcap = NULL;
    char *sendbuf = NULL; long sendcap = 0;
    char *recvbuf = NULL; long recvcap = 0;
    long *ctrl = malloc((size + 1) * sizeof(long));
    long long total_lines = 0, nblocks = 0;
    if (rank == 0) {
        R.cap = 1 << 16; R.buf = malloc(R.cap);
        blk = malloc(size * sizeof(char *));
        blkcap = malloc(size * sizeof(long));
        for (int s = 0; s < size; s++) { blkcap[s] = 1 << 12; blk[s] = malloc(blkcap[s]); }
        if (!R.buf || !blk || !blkcap || !ctrl) { fprintf(stderr, "Napaka: premalo pomnilnika.\n"); MPI_Abort(MPI_COMM_WORLD, 1); }
    } else if (!ctrl) {
        fprintf(stderr, "Napaka: premalo pomnilnika.\n"); MPI_Abort(MPI_COMM_WORLD, 1);
    }

    for (;;) {
        if (rank == 0) {
            int any = 0;
            for (int s = 0; s < size; s++) {
                long len = 0;
                for (long l = 0; l < N; l++) {
                    const char *lp; long ll;
                    if (!next_line(&R, &lp, &ll)) break;
                    if (len + ll > blkcap[s]) {
                        while (len + ll > blkcap[s]) blkcap[s] *= 2;
                        blk[s] = realloc(blk[s], blkcap[s]);
                        if (!blk[s]) { fprintf(stderr, "Napaka: premalo pomnilnika.\n"); MPI_Abort(MPI_COMM_WORLD, 1); }
                    }
                    memcpy(blk[s] + len, lp, ll);
                    len += ll;
                    total_lines++;
                }
                ctrl[1 + s] = len;
                if (len > 0) { any = 1; nblocks++; }
            }
            ctrl[0] = any ? 0 : 1;
        }

        MPI_Bcast(ctrl, size + 1, MPI_LONG, 0, MPI_COMM_WORLD);
        if (ctrl[0]) break;

        long maxlen = 0;
        for (int s = 0; s < size; s++) if (ctrl[1 + s] > maxlen) maxlen = ctrl[1 + s];

        if (maxlen > recvcap) { recvcap = maxlen; recvbuf = realloc(recvbuf, recvcap); }
        if (rank == 0) {
            if ((long)size * maxlen > sendcap) { sendcap = (long)size * maxlen; sendbuf = realloc(sendbuf, sendcap); }
            for (int s = 0; s < size; s++)
                memcpy(sendbuf + (long)s * maxlen, blk[s], ctrl[1 + s]);
        }

        MPI_Scatter(sendbuf, (int)maxlen, MPI_CHAR, recvbuf, (int)maxlen, MPI_CHAR, 0, MPI_COMM_WORLD);

        obdelaj_blok(recvbuf, ctrl[1 + rank], local_sum);
    }

    long long *gathered = (rank == 0) ? malloc(size * 3 * sizeof(long long)) : NULL;
    MPI_Gather(local_sum, 3, MPI_LONG_LONG, gathered, 3, MPI_LONG_LONG, 0, MPI_COMM_WORLD);
    double t_total = MPI_Wtime() - t_start;

    if (rank == 0) {
        long long s1 = 0, s2 = 0, s3 = 0;
        for (int p = 0; p < size; p++) { s1 += gathered[3 * p]; s2 += gathered[3 * p + 1]; s3 += gathered[3 * p + 2]; }

        if (total_lines == 0) {
            fprintf(stderr, "Napaka: vhod je prazen.\n");
        } else {
            printf("Procesov:        %d\n", size);
            printf("Vrstic na blok:  %ld\n", N);
            printf("Blokov:          %lld\n", nblocks);
            printf("Vrstic:          %lld\n", total_lines);
            printf("Vsota f1:        %lld\n", s1);
            printf("Vsota f2:        %lld\n", s2);
            printf("Vsota f3:        %lld\n", s3);
            printf("SKUPNA VSOTA f1 + f2 + f3 = %lld\n", s1 + s2 + s3);
            printf("Cas izvajanja:   %.3f s\n", t_total);
        }
        if (R.in != stdin) fclose(R.in);
        free(R.buf);
        for (int s = 0; s < size; s++) free(blk[s]);
        free(blk); free(blkcap); free(sendbuf); free(gathered);
    }
    free(recvbuf); free(ctrl);

    MPI_Finalize();
    return 0;
}
