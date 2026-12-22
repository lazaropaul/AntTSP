# AntTSP concurrent: fragments clau per a la validació

## 0. Idea general

- El `main` crea **T fils una sola vegada**. A cada iteració els desperta i dorm fins que tots acaben.
- Cada fil té un **bloc de formigues** (fase 1) i un **bloc de files** de la matriu de feromones (fase 2).
- Cada iteració: **fase 1** (rutes i millor) → **barrera** → **fase 2** (evaporar i dipositar a les meves files) → avisar el `main`.
- Mecanismes: **2 mutex** (`MutexControl`, `MutexMejor`), **2 variables de condició** (`CondInicio`, `CondFin`), **1 barrera**.

```
main:  lock → IteracionActual=i, Pendientes=T → broadcast(CondInicio) → wait(CondFin) → unlock → printf
fil:   wait(CondInicio) → FASE 1 → MutexMejor → BARRERA → FASE 2 → Pendientes-- → (últim) signal(CondFin)
```

---

## 1. Variables globals

```c
#include <pthread.h>

typedef struct {
    int HormigaIni, HormigaFin;     // formigues [Ini, Fin)
    int FilaIni, FilaFin;           // files de feromones [Ini, Fin)
} TArgsHilo, *PtrArgsHilo;

// Millor solució global → MutexMejor
TAnt MejorHormiga;
int MejorIteracion = 0, MejorIndice = -1;
pthread_mutex_t MutexMejor;

// Coordinació main <-> fils → MutexControl
pthread_mutex_t MutexControl;
pthread_cond_t CondInicio, CondFin;
int IteracionActual = 0, Pendientes = 0, Finalizar = 0;

pthread_barrier_t Barrera;          // entre fase 1 i fase 2

void *HiloHormigas(void *arg);
void DesbloquearMutex(void *mutex);
```

**Per què una struct?** `pthread_create` només passa **un** `void *`, i cada fil necessita 4 valors. Cada fil té **la seva** struct (`Args[t]`), mai `&i` compartit.

---

## 2. `main`: inicialització

```c
Hormigas = malloc(sizeof(TAnt)*NHormigas);
Semillas = malloc(sizeof(unsigned int)*NHormigas);
Hilos    = malloc(sizeof(pthread_t)*NThreads);
Args     = malloc(sizeof(TArgsHilo)*NThreads);
if (Hormigas==NULL || Semillas==NULL || Hilos==NULL || Args==NULL) { ...; exit(5); }

// Una llavor per formiga (determinisme)
for (int k=0; k<NHormigas; k++)
    Semillas[k] = rand();           // després de srand(5)

if (pthread_mutex_init(&MutexMejor, NULL) != 0 || pthread_mutex_init(&MutexControl, NULL) != 0 ||
    pthread_cond_init(&CondInicio, NULL) != 0 || pthread_cond_init(&CondFin, NULL) != 0 ||
    pthread_barrier_init(&Barrera, NULL, NThreads) != 0) { ...; exit(6); }

MejorHormiga.Longitud = 1e30;
```

---

## 3. `main`: repartiment equilibrat, creació i cancel·lació

```c
int hormiga = 0, fila = 0;
for (int t=0; t<NThreads; t++)
{
    Args[t].HormigaIni = hormiga;
    hormiga += NHormigas/NThreads + (t < NHormigas%NThreads);
    Args[t].HormigaFin = hormiga;

    Args[t].FilaIni = fila;
    fila += NCiudades/NThreads + (t < NCiudades%NThreads);
    Args[t].FilaFin = fila;

    if ((err = pthread_create(&Hilos[t], NULL, HiloHormigas, &Args[t])) != 0)
    {
        fprintf(stderr, "Error creando hilo %d: %s.\n", t, strerror(err));
        for (int c=0; c<t; c++) pthread_cancel(Hilos[c]);    // cancel·lar els ja creats
        for (int c=0; c<t; c++) pthread_join(Hilos[c], NULL);
        exit(6);
    }
}
```

**Repartiment:** base `N/T`, i els `N%T` primers fils en reben un més. Exemple amb 10 formigues i 4 fils: **3, 3, 2, 2**. No queda cap formiga sense assignar i la diferència màxima entre fils és 1.

---

## 4. `main`: bucle d'iteracions

```c
for (Iteracion=1; Iteracion<=NIteraciones; Iteracion++)
{
    pthread_mutex_lock(&MutexControl);
    IteracionActual = Iteracion;            // "hi ha una iteració nova"
    Pendientes = NThreads;                  // "espero T fils"
    pthread_cond_broadcast(&CondInicio);    // desperta TOTS els fils
    while (Pendientes > 0)                  // while: despertars espuris
        pthread_cond_wait(&CondFin, &MutexControl);   // deixa anar el mutex i dorm
    pthread_mutex_unlock(&MutexControl);

    // Els fils estan aturats: es pot llegir MejorHormiga sense mutex
    if (MejorIteracion == Iteracion) {
        printf("\nIter %d Mejor -> ", Iteracion);
        MostrarHormiga(&MejorHormiga);
        printf("\n");
    }
    if (Iteracion % 100 == 0 || Iteracion == 1)
        printf("\rIter %d Mejor Camino ==>  %.1f.", Iteracion, MejorHormiga.Longitud);
}
```

1. El `main` agafa el mutex i anuncia la iteració.
2. `broadcast` desperta els fils, però no poden avançar fins que el `main` deixa el mutex.
3. `cond_wait` **deixa anar el mutex i adorm el main** en una sola operació atòmica. Els fils treballen.
4. L'últim fil fa `signal(CondFin)` i el `main` es desperta **amb el mutex agafat** i torna a comprovar el `while`.

---

## 5. `main`: finalització

```c
pthread_mutex_lock(&MutexControl);
Finalizar = 1;
pthread_cond_broadcast(&CondInicio);        // desperta els fils perquè surtin
pthread_mutex_unlock(&MutexControl);

for (int t=0; t<NThreads; t++)
    if ((err = pthread_join(Hilos[t], NULL)) != 0)
        fprintf(stderr, "Error join hilo %d: %s.\n", t, strerror(err));

pthread_barrier_destroy(&Barrera);
pthread_cond_destroy(&CondInicio);   pthread_cond_destroy(&CondFin);
pthread_mutex_destroy(&MutexControl); pthread_mutex_destroy(&MutexMejor);
free(Hilos); free(Args); free(Semillas); free(Hormigas);
```

---

## 6. Fil treballador

```c
void *HiloHormigas(void *arg)
{
    PtrArgsHilo args = (PtrArgsHilo) arg;
    int iter = 0, final, err;

    while (1)
    {
        // Esperar una iteració nova (o el final)
        pthread_mutex_lock(&MutexControl);
        pthread_cleanup_push(DesbloquearMutex, &MutexControl);
        while (IteracionActual == iter && !Finalizar)
            pthread_cond_wait(&CondInicio, &MutexControl);
        iter  = IteracionActual;
        final = Finalizar;
        pthread_cleanup_pop(1);             // 1 = executa'l: fa l'unlock
        if (final) break;

        // FASE 1: les meves rutes i la millor local
        int mejor = -1;
        for (int k=args->HormigaIni; k<args->HormigaFin; k++) {
            memset(&Hormigas[k], 0, sizeof(TAnt));
            CrearSolucion(&Hormigas[k], &Semillas[k]);
            if (mejor < 0 || Hormigas[k].Longitud < Hormigas[mejor].Longitud)
                mejor = k;
        }

        // Millor global: UN lock per fil i iteració; desempat per índex
        if (mejor >= 0) {
            pthread_mutex_lock(&MutexMejor);
            if (Hormigas[mejor].Longitud < MejorHormiga.Longitud ||
               (Hormigas[mejor].Longitud == MejorHormiga.Longitud &&
                iter == MejorIteracion && mejor < MejorIndice)) {
                memcpy(&MejorHormiga, &Hormigas[mejor], sizeof(TAnt));
                MejorIteracion = iter;
                MejorIndice = mejor;
            }
            pthread_mutex_unlock(&MutexMejor);
        }

        // BARRERA: totes les rutes acabades abans de tocar les feromones
        err = pthread_barrier_wait(&Barrera);
        if (err != 0 && err != PTHREAD_BARRIER_SERIAL_THREAD) { ...; exit(7); }

        // FASE 2: les meves files (disjuntes → sense mutex)
        EvaporarFeromonas(args->FilaIni, args->FilaFin);
        DepositarFeromonas(args->FilaIni, args->FilaFin);

        // Avisar que he acabat
        pthread_mutex_lock(&MutexControl);
        Pendientes--;
        if (Pendientes == 0)
            pthread_cond_signal(&CondFin);  // l'últim desperta el main
        pthread_mutex_unlock(&MutexControl);
    }
    return NULL;
}

void DesbloquearMutex(void *mutex)          // gestor de neteja de la cancel·lació
{
    pthread_mutex_unlock((pthread_mutex_t *) mutex);
}
```

**Per què `iter` local?** És l'última iteració que ha fet el fil. Si `IteracionActual != iter`, n'hi ha una de nova. Si el fil arriba tard al `wait`, ja veu el número nou i no s'adorm, així que l'avís no es perd.

---

## 7. Feromones per files (`Ant.c`)

```c
void EvaporarFeromonas(int fila_ini, int fila_fin)
{
    for (int i=fila_ini; i<fila_fin; i++)
        for (int j=0; j<NCiudades; j++) {
            MatrizFeromonas[i][j] *= (1.0 - DEVAPORATION);
            if (MatrizFeromonas[i][j] < DTAU_MIN) MatrizFeromonas[i][j] = DTAU_MIN;
        }
}

void DepositarFeromonas(int fila_ini, int fila_fin)
{
    for (int k=0; k<NHormigas; k++) {                 // TOTES les formigues, en ordre
        double contribution = DQ / Hormigas[k].Longitud;
        for (int i=0; i<NCiudades; i++) {
            int from = Hormigas[k].Camino[i];
            int to   = Hormigas[k].Camino[(i + 1) % NCiudades];

            if (from >= fila_ini && from < fila_fin) {  // la fila 'from' és meva?
                MatrizFeromonas[from][to] += contribution;
                if (MatrizFeromonas[from][to] > DTAU_MAX) MatrizFeromonas[from][to] = DTAU_MAX;
            }
            if (to >= fila_ini && to < fila_fin) {      // la fila 'to' és meva?
                MatrizFeromonas[to][from] += contribution;
                if (MatrizFeromonas[to][from] > DTAU_MAX) MatrizFeromonas[to][from] = DTAU_MAX;
            }
        }
    }
}
```

**El propietari calcula:** cada **fil** és l'únic que escriu a les seves files, així que no hi ha curses i no cal mutex. Recorre les formigues **en el mateix ordre que la versió seqüencial**, de manera que cada cel·la rep les sumes en el mateix ordre i el resultat és idèntic bit a bit amb qualsevol T. En coma flotant, `(0.1+0.2)+0.3 ≠ 0.1+(0.2+0.3)`.

---

## 8. Aleatorietat per formiga (`Tsp.c` i `Ant.c`)

```c
double random_double_r(unsigned int *semilla) {
    return (double)rand_r(semilla) / RAND_MAX;
}
// A EscogerSiguienteCiudad: random_double()  →  random_double_r(semilla)
// CrearSolucion(PtrAnt ant, unsigned int *semilla)
```

`rand()` té **un sol estat compartit**. L'ordre en què el fan servir els fils depèn del planificador, així que el resultat no seria determinista, i a més els fils s'hi serialitzen. Amb una llavor per **formiga** (no per fil), el resultat no depèn de quin fil la processa.

---

## 9. Preguntes probables

| Pregunta | Resposta curta |
|---|---|
| Per què `while` i no `if` abans de `cond_wait`? | Per protegir-se dels despertars espuris: cal tornar a comprovar la condició |
| Per què `broadcast` i no `signal` per començar? | `signal` només desperta un fil; cal despertar-los tots |
| Per què `signal` per acabar? | Només hi ha un fil esperant a `CondFin`: el `main` |
| Per què `Pendientes--` va dins el mutex? | No és atòmic (llegir, restar, escriure). Si se'n perd un, el `main` dorm per sempre |
| Es pot fer `cond_wait` sense el mutex agafat? | **No.** És comportament indefinit, i l'avís es podria perdre entre comprovar i adormir-se |
| Per a què serveix la barrera? | La fase 2 escriu a la matriu que la fase 1 llegeix, i llegeix els camins de totes les formigues |
| Cal una barrera al final de la iteració? | No: el `main` no fa `broadcast` fins que `Pendientes == 0`, i això ja fa de barrera |
| Hi ha espera activa? | No: tot són `cond_wait` i `barrier_wait` |
| Per què un millor local? | 1 lock per fil i iteració, en lloc d'1 per formiga |
| Per què el desempat per índex? | Amb longituds iguals guanyaria el fil més ràpid. Així es comporta com la versió seqüencial |
| Per què `pthread_cleanup_push`? | Si un fil es cancel·la dins `cond_wait`, recupera el mutex abans de morir. Sense el gestor, el mutex quedaria agafat i bloquejaria els altres |
| Quants fils hi ha? | Exactament `-t`. El `main` només coordina i dorm |
| Per què no paral·lelitzar `EscogerSiguienteCiudad`? | Cada pas depèn de l'anterior i només hi ha C ≈ 50 ciutats: el gra és massa fi |
| Rendiment? | tsp50: 2,6× amb 4 fils i 2,8× amb 6. Amb més de 4 fils (4 nuclis físics, hyperthreading) no millora |

---

## 10. API pthread

```c
int  pthread_create(pthread_t *th, const pthread_attr_t *attr, void *(*fn)(void *), void *arg);
int  pthread_join(pthread_t th, void **ret);
int  pthread_cancel(pthread_t th);
void pthread_cleanup_push(void (*fn)(void *), void *arg);   void pthread_cleanup_pop(int execute);

int  pthread_mutex_init(pthread_mutex_t *m, const pthread_mutexattr_t *attr);
int  pthread_mutex_lock(pthread_mutex_t *m);      int pthread_mutex_unlock(pthread_mutex_t *m);
int  pthread_mutex_destroy(pthread_mutex_t *m);

int  pthread_cond_init(pthread_cond_t *c, const pthread_condattr_t *attr);
int  pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m);
int  pthread_cond_signal(pthread_cond_t *c);      int pthread_cond_broadcast(pthread_cond_t *c);
int  pthread_cond_destroy(pthread_cond_t *c);

int  pthread_barrier_init(pthread_barrier_t *b, const pthread_barrierattr_t *attr, unsigned count);
int  pthread_barrier_wait(pthread_barrier_t *b);  // retorna 0 o PTHREAD_BARRIER_SERIAL_THREAD
int  pthread_barrier_destroy(pthread_barrier_t *b);

int  rand_r(unsigned int *seed);
```

Les funcions pthread **retornen el codi d'error** (0 si tot va bé) i no fan servir `errno`. Per mostrar-lo, `strerror(err)`.
