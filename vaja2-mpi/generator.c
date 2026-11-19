#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "vhod.txt";
    long long target = (argc > 2 ? atoll(argv[2]) : 1024) * 1024LL * 1024LL;
    const char letters[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";

    FILE *out = fopen(path, "wb");
    if (!out) { perror(path); return 1; }
    setvbuf(out, NULL, _IOFBF, 1 << 24);
    srand(12345);

    long long written = 0;
    while (written < target) {
        int words = 1 + rand() % 20;
        for (int w = 0; w < words; w++) {
            if (w > 0) { fputc(' ', out); written++; }
            int len = 1 + rand() % 15;
            for (int k = 0; k < len; k++)
                fputc(letters[rand() % 52], out);
            written += len;
        }
        fputc('\n', out);
        written++;
    }
    fclose(out);
    printf("Zapisano %lld bajtov v %s\n", written, path);
    return 0;
}
