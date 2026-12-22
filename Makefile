CC = gcc
LD = gcc
# -pthread: compilar i enllaçar amb la llibreria de fils POSIX.
# S'ha tret -pg: gprof només perfila el fil principal i afegeix sobrecost a les mesures.
CFLAGS = -g -O3 -Wall -pedantic -pthread -c
LDFLAGS = -O3 -pthread -o

# libraries
LIBS = -L. -lm
INCLUDES = -I.

# Treat NT and non-NT windows the same
ifeq ($(OS),Windows_NT)
	OS = Windows
endif

ifeq ($(OS),Windows)
	EXE = .exe
	DEL = del
else	#assume Linux/Unix
	EXE =
	DEL = rm -f
endif

all:	AntTspConc$(EXE) AntTspSec$(EXE)

OBJ = AntTspConc.o Ant.o Tsp.o

# Versió concurrent.
AntTspConc$(EXE):	$(OBJ)
		$(LD) $(LDFLAGS) $@ $(OBJ) $(LIBS)

%.o: 	%.c Ant.h Tsp.h
		$(CC) $(INCLUDES) $(CFLAGS) $< -o $@

# Versió seqüencial original (per comparar temps i resultats). Mateixa optimització.
SEQ_SRC = Secuencial/AntTspSec.c Secuencial/Ant.c Secuencial/Tsp.c
AntTspSec$(EXE):	$(SEQ_SRC) Secuencial/Ant.h Secuencial/Tsp.h
		$(CC) -O3 -Wall -ISecuencial $(SEQ_SRC) $(LIBS) -o $@

# Versió concurrent que bolca la matriu final de feromones (%a) per stderr,
# per comprovar que el dipòsit és determinista bit a bit.
AntTspDebug$(EXE):	AntTspConc.c Ant.c Tsp.c Ant.h Tsp.h
		$(CC) -O3 -Wall -pthread -DDEBUG_FEROMONAS -I. AntTspConc.c Ant.c Tsp.c $(LIBS) -o $@

clean:
		$(DEL) *.o
		$(DEL) AntTspConc$(EXE) AntTspSec$(EXE) AntTspDebug$(EXE)
