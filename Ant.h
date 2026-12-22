/* ---------------------------------------------------------------
Práctica 2.
Código fuente: AntTspConc.zip
Grau Informàtica
NIF i Nombre completo autor1.
NIF i Nombre completo autor2.
--------------------------------------------------------------- */
//
// Created by Fernando Cores Prado on 21/07/2026.
//

#ifndef TSP_H
#define TSP_H

#include <stdio.h>

#include "Tsp.h"

// Constantes
#define DSolucionFile "./Results/Sol.txt"

#define DN_HORMIGAS        30
#define DN_ITERACIONES    500

#define DALPHA         1.0
#define DBETA          5.0
#define DEVAPORATION   0.5
#define DQ             100.0

#define DProbAletoria   0.25
#define DTAU_MIN        0.1
#define DTAU_MAX        10.0

// Estructuras:

typedef struct
{
    int Camino[DMAX_CIUDADES];
    int Visitado[DMAX_CIUDADES];
    int CiudadesVisitadas;
    double Longitud;
} TAnt, *PtrAnt;



// Variables globales
extern PtrAnt Hormigas;
extern int NHormigas, Iteracion;
// Estat del generador aleatori de cada formiga (Semillas[k] és de la formiga k).
// Es guarda fora de TAnt perquè la formiga es reinicia (memset) a cada iteració.
extern unsigned int *Semillas;

// Prototipos Funciones.
void CrearSolucion(PtrAnt ant, unsigned int *semilla);
int EscogerSiguienteCiudad(PtrAnt ant, int current, unsigned int *semilla);
int SeleccionarAleatoriamenteCiudadNoVisitada(PtrAnt ant, unsigned int *semilla);
int SeleccionarCiudadNoVisitadaMasCercana(PtrAnt ant, int current);
void EvaporarFeromonas(int fila_ini, int fila_fin);
void DepositarFeromonas(int fila_ini, int fila_fin);
void MostrarHormiga(PtrAnt ant);
void MostrarHormigaFichero(PtrAnt ant, FILE* fic);

#endif //TSP_H
