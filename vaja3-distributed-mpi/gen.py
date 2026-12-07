"""Generira testni vhod.
  python gen.py 1000 ident  > vhod.txt   -> enotska matrika (vsota vsake vrstice/stolpca = 1, pricakovan rezultat 2)
  python gen.py 1000 omejen > vhod.txt   -> nakljucna matrika z elementi v [0, 2/N], vse vsote <= 2 (rezultat v obsegu double)
  python gen.py 1000 rand   > vhod.txt   -> nakljucna cela stevila od -1 do 2 (vsote presezejo mejo, program javi napako)
"""
import sys, random
n = int(sys.argv[1]) if len(sys.argv) > 1 else 1000
mode = sys.argv[2] if len(sys.argv) > 2 else "ident"
print(n)
for i in range(n):
    if mode == "ident":
        print(" ".join("1" if i == j else "0" for j in range(n)))
    elif mode == "omejen":
        print(" ".join(f"{random.uniform(0, 2 / n):.8f}" for _ in range(n)))
    else:
        print(" ".join(str(random.randint(-1, 2)) for _ in range(n)))
