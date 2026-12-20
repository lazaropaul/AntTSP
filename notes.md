1. Important gestionar els erros dels fils

2. Hauriem de utilitzar varieables de condicio per evitar
    esperes actives, mirar de entendre bé aquest concepte 
    abans d'aplicar-lo

3. Hauriem de calcular un random per a cada fil, ja que rand crea una
    variable oculta en cada fil, per tant, si només executem una vegada
    rand, tots els demés fils obtindran el mateix nombre aleatori, hauriem
    de crear una variable rand per evitar que perquè rebin la llavor i facin servir rand_r en lloc de rand(), acabar d'entendre millor que esta passant amb el rand perque crec que no ho hem acabat d'entendre bé