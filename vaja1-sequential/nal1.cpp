#include <iostream>
#include <vector>
#include <iomanip>
#include <cstddef>
#include <cmath>
#include <cfloat>
#include <mpi.h>

using namespace std;

int main(int argc, char *argv[])
{
    MPI_Init(&argc, &argv);

    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    if (size != 2) {
        if (rank == 0)
            cerr << "Napaka: program je treba zagnati z natanko 2 procesoma (mpirun -n 2 ...)." << endl;
        MPI_Finalize();
        return 1;
    }

    int n = 0;
    int ok = 1;
    vector<double> m;

    if (rank == 0) {
        ios::sync_with_stdio(false);
        if (!(cin >> n) || n < 1) {
            cerr << "Napaka: neveljavna velikost matrike N." << endl;
            ok = 0;
        } else {
            m.resize(static_cast<size_t>(n) * n);
            for (size_t k = 0; k < m.size(); k++) {
                if (!(cin >> m[k])) {
                    cerr << "Napaka: neveljaven ali manjkajoc element matrike (indeks " << k << ")." << endl;
                    ok = 0;
                    break;
                }
            }
        }
    }

    MPI_Bcast(&ok, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if (!ok) {
        MPI_Finalize();
        return 1;
    }

    MPI_Bcast(&n, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if (rank != 0)
        m.resize(static_cast<size_t>(n) * n);
    MPI_Bcast(m.data(), n * n, MPI_DOUBLE, 0, MPI_COMM_WORLD);

    const double limit = pow(DBL_MAX / 4.0, 1.0 / n);

    MPI_Barrier(MPI_COMM_WORLD);
    double t0 = MPI_Wtime();

    double f = 1.0;
    int localOk = 1;
    if (rank == 0) {
        int izpisov = 0;
        for (int i = 0; i < n; i++) {
            double s = 0.0;
            for (int j = 0; j < n; j++)
                s += m[static_cast<size_t>(i) * n + j];
            if (!(fabs(s) <= limit))
                localOk = 0;
            f *= s;

            while (izpisov < 10 && (i + 1) * 10 >= (izpisov + 1) * n) {
                izpisov++;
                cout << fixed << setprecision(6) << "Čas med izvajanjem (" << izpisov * 10
                     << " %): " << (MPI_Wtime() - t0) << " sekund" << endl;
            }
        }
    } else {
        vector<double> col(n, 0.0);
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++)
                col[j] += m[static_cast<size_t>(i) * n + j];
        for (int j = 0; j < n; j++) {
            if (!(fabs(col[j]) <= limit))
                localOk = 0;
            f *= col[j];
        }
    }

    double result = 0.0;
    MPI_Reduce(&f, &result, 1, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Allreduce(&localOk, &ok, 1, MPI_INT, MPI_MIN, MPI_COMM_WORLD);

    double t1 = MPI_Wtime();

    if (!ok) {
        if (rank == 0)
            cerr << "Napaka: vsota neke vrstice ali stolpca presega mejo " << limit
                 << " za N = " << n << "; rezultat bi presegel obseg tipa double." << endl;
        MPI_Finalize();
        return 1;
    }

    if (rank == 0) {
        cout << defaultfloat << setprecision(15) << "Rezultat: " << result << endl;
        cout << fixed << setprecision(6) << "Čas izvajanja algoritma: " << (t1 - t0) << " sekund" << endl;
    }

    MPI_Finalize();
    return 0;
}
