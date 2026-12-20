#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <time.h>

#include "Ant.h"

// Prototipos Funciones:

int main(int argc, char **argv)
{
    char *CiudadesFileName=NULL, *SolucionFileName=NULL;
    int NIteraciones=DN_ITERACIONES, NThreads=1;
    int par;
    TAnt MejorHormiga;
    struct timespec inicio, fin;

    // Procesar argumentos
    if (argc > 11) {
        fprintf(stderr, "Uso: AntTspSec [-c <fic_ciudades>] [-s <fichero_sol>] [-h <num_hormigas>] [-i <num_iteraciones>] [-t <num_hilos>]\n");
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

    //srand(time(NULL));
    srand(5);

    if (CiudadesFileName==NULL)
        Inicializar_Ciudades_Random();
    else
        Inicializar_Ciudades_Fichero(CiudadesFileName);

    // Reservar memoria hormigas
    Hormigas = malloc(sizeof(TAnt)*NHormigas);
    if (Hormigas==NULL)  {
        fprintf(stderr,"[Main] Error reserva memoria vector hormigas.\n");
        exit(5);
    }

    /* LINIA PENSAMENT
    * Creem aqui el pool de fils perque només l'hem de crear una vegada
    * al principi de la execució del codi
    */

    //double inicio = clock();
    clock_gettime(CLOCK_MONOTONIC, &inicio);

    MejorHormiga.Longitud = 1e30;

    /* Bucle principal del algoritmo. Que ejecuta N Iteraciones. */
    for(Iteracion=1; Iteracion<=NIteraciones; Iteracion++)
    {
        // Se procesan todas las hormigas en cada iteración
        for(int k=0; k<NHormigas; k++)
        {
            /* LINIA PENSAMENT
             * Per cada formiga, crear una tasca i assignar-la 
             * al pool de fils perque sigui processada
            */
            // Inicializar Hormigas
            memset(&(Hormigas[k]),0,sizeof(TAnt));

            // Se genera la solución de la hormiga
            CrearSolucion(&(Hormigas[k]));

            /* LINIA PENSAMENT
            * Al actualitzar hem d'anar amb compte ja que no podem tindre
            * condicions de carrera, per això hauriem de iniciar un mutex
            * que permeti entrar i escriure la variable de millor ruta, 
            * i tancarlo un cop finalitzada la tasca, es important obrir i tancar en el minim nombre d'instruccions
            * possible, per aixo hauriem de evitar que el mutex agafi coses com el printf("\n");
            * per intentar bloquejar el minim els accessos a memoria
            */
            // Se actualiza la mejor solución.
            if(Hormigas[k].Longitud < MejorHormiga.Longitud) {
                memcpy(&MejorHormiga,&(Hormigas[k]),sizeof(TAnt));
                printf("\nIter %d Mejor -> ",Iteracion);
                MostrarHormiga(&MejorHormiga);
                printf("\n");
            }
        }

        /* LINIA PENSAMENT
        * Podem anar evaporant les feromones anteriors mentres
        * les formigues acaben de calcular les noves rutes, suposant
        * que les formigues no necessiten la informació de evaporar
        * per aixo podriem copiar l'array de feromones en una variable
        * temporal, aixi mentres les formigues utilitzen el array de feromones
        * el fil principal pot anar avançant feina i evaporant les feromones
        * del array real, crec que aixo es una tecnica real, maximitzem la
        * paralelització de les tasques al maxim
        */

        // Se evaporan las feromonas.
        EvaporarFeromonas();

        /* LINIA PENSAMENT
        * Aqui hem de introduir una barrera, ja que fins que totes les formigues
        * no hagin acabat de calcular les seves rutes, no podem calcular la nova
        * matriu de feromones a partir de les rutes que han generat les formigues
        */

        // Se depositan nuevas feromonas asociadas con los nuevos caminos/soluciones.
        DepositarFeromonas();

        if(Iteracion % 100 == 0 || Iteracion == 1) {
            printf("\rIter %d Mejor Camino ==>  %.1f.                                                                                   ",Iteracion, MejorHormiga.Longitud);
            //MostrarHormiga(&MejorHormiga);
        }
    }

    // Mostramos mejor solución por pantalla.
    //double t = (double)(clock() - inicio) / CLOCKS_PER_SEC;
    clock_gettime(CLOCK_MONOTONIC, &fin);
    double tiempo_total = (fin.tv_sec - inicio.tv_sec) +
                          (fin.tv_nsec - inicio.tv_nsec) / 1e9;
    printf("\n[TSP] Tiempo requerido solventar TSP con %d ciudades: %05.6f secs con %d hormigas, %d Threads y %d iteraciones.\n", NCiudades, tiempo_total, NHormigas, NThreads, Iteracion-1);
    printf("      Mejor solución encontrada con longitud %.1f:",MejorHormiga.Longitud);
    MostrarHormiga(&MejorHormiga);
    printf("\n");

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
    }

    return 0;
}
