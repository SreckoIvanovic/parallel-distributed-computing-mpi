# Parallel & Distributed Computing · MPI

Lab work for **Parallel and Distributed Computing** (*Paralelno in porazdeljeno računanje*), FERI Maribor, 3rd year.
The same matrix task is solved three ways: sequentially, in parallel with MPI on one machine, and distributed
across two physical laptops.

| Folder | What it does |
|---|---|
| `vaja1-sequential` | Sequential C++ reference solution, input validation (`bad*.txt`) and a generator for large inputs |
| `vaja2-mpi` | MPI in C: one version with point-to-point `MPI_Send`/`MPI_Recv`, one with `MPI_Scatter`/`MPI_Gather` |
| `vaja3-distributed-mpi` | The task run on two laptops (Ubuntu 24.04 in WSL2, Open MPI 4.1.6) connected over a Tailscale network, with a node connectivity test and a setup guide for the second node |

## Run

```bash
# sequential
g++ -O2 -o nal1 vaja1-sequential/nal1.cpp && ./nal1 < vaja1-sequential/primer.txt

# MPI on one machine (4 processes)
mpicc -O2 -o mpi_vaja2 vaja2-mpi/mpi_vaja2.c
mpirun -np 4 ./mpi_vaja2 vaja2-mpi/primer.txt

# distributed: fill in vaja3-distributed-mpi/hosts with your node addresses
mpirun --hostfile vaja3-distributed-mpi/hosts -np 2 ./program
```

Large test inputs are generated with `gen.py` / `generator.c` instead of being committed.
