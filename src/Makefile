CC      ?= cc
# -ffp-contract=off : pas de fusion multiplication-addition, pour que
# tous les algorithmes fassent exactement les mêmes calculs flottants.
CFLAGS  ?= -std=c11 -Wall -Wextra -O2 -ffp-contract=off
LDLIBS   = -lm -pthread

OBJETS  = commun.o monde.o algos.o naif.o grille.o hachage.o kdtree.o sap.o parallele.o

.PHONY: all test bench dynamique grille etendue parallele svg tout graphiques clean

all: spatial

spatial: main.o bench.o visu.o $(OBJETS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

tests: tests.o $(OBJETS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

test: tests
	./tests

# Les mesures écrivent dans ../resultats et les figures dans ../figures.
bench: spatial
	cd .. && ./src/spatial bench

dynamique: spatial
	cd .. && ./src/spatial dynamique

grille: spatial
	cd .. && ./src/spatial grille

etendue: spatial
	cd .. && ./src/spatial etendue

parallele: spatial
	cd .. && ./src/spatial parallele

svg: spatial
	cd .. && ./src/spatial svg

tout: spatial
	cd .. && ./src/spatial tout

graphiques:
	cd .. && python3 graphiques.py

%.o: %.c *.h
	$(CC) $(CFLAGS) -c $<

clean:
	rm -f *.o spatial tests
