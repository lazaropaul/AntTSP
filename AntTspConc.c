/* ---------------------------------------------------------------
Práctica 2.
Código fuente: AntTspConc.zip
Grau Informàtica
NIF i Nombre completo autor1.
NIF i Nombre completo autor2.
--------------------------------------------------------------- */

/* Versió concurrent:
   - El main crea NThreads fils una sola vegada. A cada iteració els desperta (CondInicio)
     i espera, sense espera activa, que tots acabin (CondFin)
   - Cada fil té un bloc de formigues i un bloc de files de la matriu de feromones,
     repartits de manera equilibrada.
   - Cada fil construeix les rutes de les seves formigues i actualitza la millor solució
     (MutexMejor) -> barrera -> evapora i diposita feromones a les seves files
   - Resultat determinista, llavor rand_r per formiga, dipòsit per files (veure Ant.c) i
     desempat de la millor solució per (iteració, índex de formiga), com en seqüencial */

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <time.h>
#include <pthread.h>

#include "Ant.h"

/*
* Definim un struct perque la funció pcreate_thread requereix arguments de
* tipus void per definir el inici i final de cada tasca
* veure 01_reparto_trabajo.c
*/ 

typedef struct
{
    int HormigaIni, HormigaFin;     // Formigues [HormigaIni, HormigaFin)
    int FilaIni, FilaFin;           // Files de la matriu de feromones [FilaIni, FilaFin)
} TArgsHilo, *PtrArgsHilo;

// Millor solució global, assegurem la escriptura concurrent de la variable amb un mutex.
TAnt MejorHormiga;
int MejorIteracion = 0, MejorIndice = -1;
pthread_mutex_t MutexMejor;

// Coordinació main amb els fils, basicament el que controla els passos
pthread_mutex_t MutexControl;
pthread_cond_t CondInicio, CondFin;
int IteracionActual = 0, Pendientes = 0, Finalizar = 0;

// Barrera per esperar que totes les formigues han acabat abans d'actualitzar el mapa de feromones
pthread_barrier_t Barrera;

// Prototipos Funciones
// Es defineixen aqui per utilitzarles mes tard
void *HiloHormigas(void *arg);
void DesbloquearMutex(void *mutex);

int main(int argc, char **argv)
{
    char *CiudadesFileName=NULL, *SolucionFileName=NULL;
    int NIteraciones=DN_ITERACIONES, NThreads=1;
    int par, err;
    struct timespec inicio, fin;
    //On guardarem els threads i els seus arguments
    pthread_t *Hilos;
    TArgsHilo *Args;

    // Procesar argumentos
    if (argc > 11) {
        fprintf(stderr, "Uso: AntTspConc [-c <fic_ciudades>] [-s <fichero_sol>] [-h <num_hormigas>] [-i <num_iteraciones>] [-t <num_hilos>]\n");
        return 1;
    }

    // Procesar parámetros opcionales
    for(par=1; par<argc && argv[par][0]=='-'; par++)
    {
        if (argv[par][0]=='-')
        {
            switch(argv[par][1])
            {
                case 'c':
                    CiudadesFileName = argv[++par];
                    break;

                case 's':
                    SolucionFileName = argv[++par];
                    break;

                case 'h':
                    NHormigas = atoi(argv[++par]);
                    break;

                case 'i':
                    NIteraciones = atoi(argv[++par]);
                    break;

                case 't':
                    NThreads = atoi(argv[++par]);
                    break;

                default:
                    fprintf(stderr, "Error, el parametro opcional %d es incorrecto (%s).\n", par, argv[par]);
                    return 2;
            }
        }
    }

    //Perque no peti si es fa testing
    if (NThreads < 1 || NHormigas < 1) {
        fprintf(stderr, "Error, el numero de hilos y de hormigas tiene que ser >= 1.\n");
        return 2;
    }

    //srand(time(NULL));
    srand(5);

    if (CiudadesFileName==NULL)
        Inicializar_Ciudades_Random();
    else
        Inicializar_Ciudades_Fichero(CiudadesFileName);

    // Reservar memoria hormigas
    // Reservar memoria també per a les dades necessaries per al programa
    Hormigas = malloc(sizeof(TAnt)*NHormigas);
    Semillas = malloc(sizeof(unsigned int)*NHormigas);
    Hilos = malloc(sizeof(pthread_t)*NThreads);
    Args = malloc(sizeof(TArgsHilo)*NThreads);
    if (Hormigas==NULL || Semillas==NULL || Hilos==NULL || Args==NULL)  {
        fprintf(stderr,"[Main] Error reserva memoria vector hormigas.\n");
        exit(5);
    }

    // Una llavor per formiga, el resultat no depèn de quin fil processa cada formiga
    // Rand guarda la llavor generada en una variable "oculta" interna, per tant, 
    // si aquesta llavor es utilitzada per tots els fils, aixo podria donar lloc a determinisme
    // per garantir que els resultats no són sempre els mateixos, generem una llavor diferent per fil
    for (int k=0; k<NHormigas; k++)
        Semillas[k] = rand();

    // Inicialitzar mecanismes de sincronització
    if (pthread_mutex_init(&MutexMejor, NULL) != 0 || pthread_mutex_init(&MutexControl, NULL) != 0 ||
        pthread_cond_init(&CondInicio, NULL) != 0 || pthread_cond_init(&CondFin, NULL) != 0 ||
        pthread_barrier_init(&Barrera, NULL, NThreads) != 0) {
        fprintf(stderr,"[Main] Error inicializando la sincronizacion.\n");
        exit(6);
    }

    MejorHormiga.Longitud = 1e30;

    // Crear el pool de fils una única vegada, amb repartiment equilibrat, cada fil rep N/T
    // formigues (i files) i els N%T primers en reben una més
    // See 01_reparto_trabajo.c
    int hormiga = 0, fila = 0;
    for (int t=0; t<NThreads; t++)
    {
        Args[t].HormigaIni = hormiga; //Aquest son els args que li passem al fil perque pugui processar la tasca
        /*
        * Exemple repartiment:
        * La base és 10form/4fils = 2 i el residu és 10%4 = 2, així que els fils 0 i 1 en reben una de més.
        */
        hormiga += NHormigas/NThreads + (t < NHormigas%NThreads);
        Args[t].HormigaFin = hormiga;

        Args[t].FilaIni = fila;
        fila += NCiudades/NThreads + (t < NCiudades%NThreads);
        Args[t].FilaFin = fila;

        //Creació dels fils
        if ((err = pthread_create(&Hilos[t], NULL, HiloHormigas, &Args[t])) != 0)
        {
            // Cancel·lar els fils ja creats (estan esperant la primera iteració)
            // Entrem aqui només en cas de error i finalitzem de manera delicada els processos
            fprintf(stderr, "[Main] Error creando hilo %d: %s.\n", t, strerror(err));
            for (int c=0; c<t; c++)
                //Aixo els envia la senyal perque acabin, no els mata directament
                pthread_cancel(Hilos[c]);
            for (int c=0; c<t; c++)
                // Com que no els mata directament, hem d'esperar a que acabin tots abans de tancar el programa
                pthread_join(Hilos[c], NULL);
            exit(6);
        }
    }

    //double inicio = clock();
    clock_gettime(CLOCK_MONOTONIC, &inicio);

    /* Bucle principal del algoritmo. Que ejecuta N Iteraciones. */
    for(Iteracion=1; Iteracion<=NIteraciones; Iteracion++)
    {
         /* Llançar la iteració i esperar que tots els fils acabin:
         * 1. Amb el mutex agafat s'anuncia la iteració nova i quants fils han d'acabar
         * 2. broadcast desperta tots els fils, que no avancen fins que el main deixa el mutex
         * 3. cond_wait deixa anar el mutex (els fils comencen a treballar) i adorm el main
         *    fins que l'últim fil fa signal(CondFin). En despertar, torna a tenir el mutex
         * 4. El while torna a comprovar Pendientes per si el main s'ha despertat sense motiu
         */
        pthread_mutex_lock(&MutexControl);
        IteracionActual = Iteracion;
        Pendientes = NThreads;
        pthread_cond_broadcast(&CondInicio);
        while (Pendientes > 0)
            pthread_cond_wait(&CondFin, &MutexControl);
        pthread_mutex_unlock(&MutexControl);

        // Els fils estan aturats, es pot llegir la millor solució sense competir amb ells
        if (MejorIteracion == Iteracion) {
            printf("\nIter %d Mejor -> ",Iteracion);
            MostrarHormiga(&MejorHormiga);
            printf("\n");
        }

        if(Iteracion % 100 == 0 || Iteracion == 1) {
            printf("\rIter %d Mejor Camino ==>  %.1f.                                                                                   ",Iteracion, MejorHormiga.Longitud);
            //MostrarHormiga(&MejorHormiga);
        }
    }

    // Avisar els fils que s'ha acabat i esperar-los
    pthread_mutex_lock(&MutexControl);
    Finalizar = 1;
    pthread_cond_broadcast(&CondInicio);
    pthread_mutex_unlock(&MutexControl);
    for (int t=0; t<NThreads; t++)
        if ((err = pthread_join(Hilos[t], NULL)) != 0)
            fprintf(stderr, "[Main] Error join hilo %d: %s.\n", t, strerror(err));

    // Mostramos mejor solución por pantalla.
    //double t = (double)(clock() - inicio) / CLOCKS_PER_SEC;
    clock_gettime(CLOCK_MONOTONIC, &fin);
    double tiempo_total = (fin.tv_sec - inicio.tv_sec) +
                          (fin.tv_nsec - inicio.tv_nsec) / 1e9;
    printf("\n[TSP] Tiempo requerido solventar TSP con %d ciudades: %05.6f secs con %d hormigas, %d Threads y %d iteraciones.\n", NCiudades, tiempo_total, NHormigas, NThreads, Iteracion-1);
    printf("      Mejor solución encontrada con longitud %.1f:",MejorHormiga.Longitud);
    MostrarHormiga(&MejorHormiga);
    printf("\n");

#ifdef DEBUG_FEROMONAS
    GuardarMatrizFeromonas(stderr);     // Per comprovar que el dipòsit és determinista.
#endif

    // Escritura solución en fichero salida.
    if (SolucionFileName!=NULL)
    {
        FILE *f = fopen(SolucionFileName, "w");
        if (f==NULL) {
            fprintf(stderr, "Error abrir fichero solución %s.\n",SolucionFileName);
            return 2;
        }
        fprintf(f,"\n[TSP] Tiempo requerido solventar TSP con %d ciudades: %05.6f secs con %d hormigas, %d Threads y %d iteraciones.\n", NCiudades, tiempo_total, NHormigas, NThreads, Iteracion-1);
        fprintf(f,"      Mejor solución encontrada con longitud %.1f:",MejorHormiga.Longitud);
        MostrarHormigaFichero(&MejorHormiga, f);
        fclose(f);
    }

    // Alliberar recursos.
    pthread_barrier_destroy(&Barrera);
    pthread_cond_destroy(&CondInicio);
    pthread_cond_destroy(&CondFin);
    pthread_mutex_destroy(&MutexControl);
    pthread_mutex_destroy(&MutexMejor);
    free(Hilos); free(Args); free(Semillas); free(Hormigas);

    return 0;
}


/* Codi de cada fil del pool */
void *HiloHormigas(void *arg)
{
    PtrArgsHilo args = (PtrArgsHilo) arg;
    int iter = 0, final, err;

    while (1)
    {
        // Esperar que el main llanci una nova iteració (o que avisi que s'ha acabat)
        pthread_mutex_lock(&MutexControl);
        pthread_cleanup_push(DesbloquearMutex, &MutexControl);   // Si es cancel·la dins el wait
        while (IteracionActual == iter && !Finalizar)
            pthread_cond_wait(&CondInicio, &MutexControl);
        iter = IteracionActual;
        final = Finalizar;
        pthread_cleanup_pop(1);                                  // Desbloqueja MutexControl
        if (final)
            break;

        // 1. Construir les rutes de les meves formigues i quedar-me amb la millor local
        int mejor = -1;
        for (int k=args->HormigaIni; k<args->HormigaFin; k++)
        {
            memset(&(Hormigas[k]),0,sizeof(TAnt));
            CrearSolucion(&(Hormigas[k]), &(Semillas[k]));
            if (mejor < 0 || Hormigas[k].Longitud < Hormigas[mejor].Longitud)
                mejor = k;
        }

        // Actualitzar la millor global, un sol lock per fil i iteració, en cas d'empat a la
        // mateixa iteració guanya l'índex més petit (igual que la versió seqüencial)
        if (mejor >= 0) {
            pthread_mutex_lock(&MutexMejor);
            if (Hormigas[mejor].Longitud < MejorHormiga.Longitud ||
                (Hormigas[mejor].Longitud == MejorHormiga.Longitud && iter == MejorIteracion && mejor < MejorIndice)) {
                memcpy(&MejorHormiga, &(Hormigas[mejor]), sizeof(TAnt));
                MejorIteracion = iter;
                MejorIndice = mejor;
            }
            pthread_mutex_unlock(&MutexMejor);
        }

        // 2. Esperar que totes les formigues hagin acabat la ruta abans de tocar les feromones
        err = pthread_barrier_wait(&Barrera);
        if (err != 0 && err != PTHREAD_BARRIER_SERIAL_THREAD) {
            fprintf(stderr, "Error pthread_barrier_wait: %s.\n", strerror(err));
            exit(7);
        }

        // 3. Evaporar i dipositar feromones a les meves files (disjuntes, no cal mutex)
        EvaporarFeromonas(args->FilaIni, args->FilaFin);
        DepositarFeromonas(args->FilaIni, args->FilaFin);

        // 4. Avisar que ha acabat, l'últim fil desperta el main
        pthread_mutex_lock(&MutexControl);
        Pendientes--;
        if (Pendientes == 0)
            pthread_cond_signal(&CondFin);
        pthread_mutex_unlock(&MutexControl);
    }

    return NULL;
}

/* Si un fil es cancel·la mentre espera a pthread_cond_wait, allibera el mutex */
void DesbloquearMutex(void *mutex)
{
    pthread_mutex_unlock((pthread_mutex_t *) mutex);
}
