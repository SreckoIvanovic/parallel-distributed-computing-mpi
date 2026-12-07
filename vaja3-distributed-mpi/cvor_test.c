#include <stdio.h>
#include <mpi.h>

int main(int argc, char *argv[])
{
    MPI_Init(&argc, &argv);

    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    char ime[MPI_MAX_PROCESSOR_NAME];
    int dolzina;
    MPI_Get_processor_name(ime, &dolzina);

    printf("Proces %d od %d tece na racunalniku: %s\n", rank, size, ime);

    MPI_Finalize();
    return 0;
}
