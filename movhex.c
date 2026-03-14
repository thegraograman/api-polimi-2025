/* 

Chiara Santovito
Prova Finale di Algoritmi e Strutture Dati

*/

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>


#define SIZE_MAIN_HASH 89527  //dimensione hashtable (numero primo)
#define SIZE_MIN_HEAP 1250 //1300 OK
#define SIZE_CACHE 501 //dimensione cache dei percorsi

#define ROUTES_MAX 5
#define INF_POS 1000000

// Variabili Globali Mappa

uint16_t COL_MAX = 0; //MASSIMA X
uint16_t ROW_MAX = 0; //MASSIMA Y

uint8_t globalVersion = 0; //versione cache percorsi

// STRUTTURE DATI

typedef struct AirRoute {
    uint16_t x_destRoute;
    uint16_t y_destRoute;
    struct AirRoute* nextPtr;
} AirRoute;

typedef struct Hex {
    uint16_t x;              
    uint16_t y;               
    uint8_t landCost;     // Costo di attraversamento (0-100, 0=intransitabile)
    uint8_t countRoutes;
    AirRoute* airRoutes;  // Puntatore alla lista di rotte aeree
    struct Hex* next;
} Hex;


struct Hex* hexMap[SIZE_MAIN_HASH]; // Variabile globale Mappa


typedef struct HeapEntry{
    uint32_t indexVisited; 
    int distance;
}HeapEntry;

typedef struct MinHeap{
    HeapEntry* heapEntry;
    uint16_t size;
}MinHeap;


typedef struct CacheEntry{
    uint16_t x_start, y_start, x_dest, y_dest;
    uint32_t cost;
    uint8_t version;
    struct CacheEntry* next; //per chaining
}CacheEntry;

typedef struct CacheMap{
    CacheEntry** bucket;
}CacheMap;

CacheMap* cacheMap = NULL; // Variabile globale cache

// Funzioni matematiche
inline int max(int a, int b) { return a > b ? a : b; };
inline int min(int a, int b) { return a < b ? a : b; };
inline int max3(int a, int b, int c){ return max(max(a, b), c); };

inline int xyTOlinear(uint16_t x, uint16_t y){ return y* (COL_MAX) + x; }

inline int linTOx(int linIndex){ return linIndex%COL_MAX ;}

inline int linTOy(int linIndex){ return  linIndex /COL_MAX;}


inline int hashMainFunc(int cord){return cord%SIZE_MAIN_HASH;}

inline bool isHexValid(int x, int y){ return ( x>= 0 && x < COL_MAX && y>= 0 && y < ROW_MAX);} //TRUE se esagono esiste

inline int hashCacheFunct(int x_start){ return x_start%SIZE_CACHE;}

int distHex(int x_start, int y_start, int x_dest, int y_dest){
    int ra = y_start;
    int qa = x_start - (y_start - (y_start & 1)) / 2;
    int sa = -ra - qa;

    int rb = y_dest;
    int qb = x_dest - (y_dest - (y_dest & 1)) / 2;
    int sb = -rb - qb;

    return max3(abs(ra - rb), abs(qa - qb), abs(sa - sb));   
}

// Funzioni gestione hashMap
Hex* findMainMap(int x, int y){ 
    int cord = xyTOlinear(x, y);
    int index = hashMainFunc(cord);

    //posizionati sulla lista -> scorri in coordinate e confronta
    Hex* curr = hexMap[index];
    
    while(curr!= NULL){
        if (curr->x == x && curr->y == y){
            return curr;   // se trovato restituiscilo
        }
        else{
            curr = curr->next;
        }
    }

    return NULL; //NON trovato -> non ancora creato 
}

Hex* insertMainMap( int x, int y, int landCost){
    int cord = xyTOlinear(x, y);
    int index = hashMainFunc(cord);

    Hex* newHex = malloc(sizeof(Hex));
    newHex->x = x;
    newHex->y = y;
    newHex->landCost = landCost;
    newHex->airRoutes = NULL;
    newHex->countRoutes = 0;
    newHex->next = hexMap[index];
    hexMap[index] = newHex;

    return newHex;
}

void freeRouteList(AirRoute** head_airRoute){ //Svuota lista di rotte aeree
    if (!head_airRoute) return;
    AirRoute* curr = *head_airRoute;
    while (curr != NULL){
        AirRoute* next = curr->nextPtr;
        free(curr);
        curr = next;
    }
    *head_airRoute = NULL;
}

inline void deleteInsertRoute(AirRoute** head_airRoute, int x_dest, int y_dest, uint8_t* countRoutes){
    AirRoute* curr = *head_airRoute;
    AirRoute* prev = NULL;
    
    while (curr!= NULL){  // se la lista non è vuota CERCA
        if (curr->x_destRoute == x_dest && curr->y_destRoute == y_dest) {
            if (prev == NULL){ // nodo in testa da elimnare
                *head_airRoute = curr->nextPtr; //la testa è il next di nodo eliminato
            } 
            else{
                prev->nextPtr = curr->nextPtr;
            }
            free(curr);
            printf("OK\n");
            (*countRoutes)--;
            return;
        }

        prev = curr;
        curr = curr->nextPtr;
    }

    //  VUOTA OPPURE NON TROVATA: AGGIUNGI in coda con controllo limite massimo di 5 rotte
    if (*countRoutes >= ROUTES_MAX) {
        printf("KO\n");
        return;
    }
    
    AirRoute* newRoute = malloc(sizeof(AirRoute));
    if (newRoute != NULL) { // memoria allocata ok
        newRoute->x_destRoute = x_dest;
        newRoute->y_destRoute = y_dest;
        newRoute->nextPtr = NULL;

        if (*head_airRoute == NULL) { // la lista era vuota
            *head_airRoute = newRoute;
        } else { // aggiunta in coda
            prev->nextPtr = newRoute;
        }

        printf("OK\n");
        (*countRoutes)++;
    }
}

int getNearHex (int x_start, int y_start, Hex* hashStart, int vicini[][2]){
    
    int countNear = 0;

    static const int dx_pari[6] = {0, 0, -1, 1, -1, -1};
    static const int dy_pari[6] = {1, -1, 0, 0, +1, -1};

    static const int dx_disp[6]  = {0, 0, -1, 1, 1, 1};
    static const int dy_disp[6]  = {1, -1, 0, 0, +1, -1};

    const int *dx = (y_start & 1) ? dx_disp : dx_pari; 
    const int *dy = (y_start & 1) ? dy_disp : dy_pari;

    
    for (int i = 0; i < 6; i++){   
        int xNear =  x_start + dx[i];
        int yNear =  y_start + dy[i];
        if (isHexValid(xNear, yNear)){
            vicini[countNear][0] = xNear;
            vicini[countNear][1] = yNear;
            countNear++;
        }
    }
    //rotte Aeree con accesso a hexMap
    if (hashStart && hashStart->countRoutes){
        for (AirRoute* curr = hashStart->airRoutes; curr; curr = curr->nextPtr) {
            vicini[countNear][0] = curr->x_destRoute;
            vicini[countNear][1] = curr->y_destRoute;
            countNear++;
        }
    }
    return countNear;
}


// funzioni gestione minHeap

MinHeap* createMinHeap(int sizeHeap){     // crea array di dimensione sizeHeap
    MinHeap* minHeap = malloc(sizeof(MinHeap));
    if (minHeap != NULL) {
        minHeap->heapEntry = malloc(sizeHeap * sizeof(HeapEntry));
        minHeap->size = 0;
    }
    return minHeap;
}

inline int leftHeap(int i){return 2*i +1;}

inline int rightHeap(int i){return 2*i +2;}

inline int parentHeap(int i){return (i-1)/2;}

static inline void popMinHeap(MinHeap* minHeap, HeapEntry* minEntryPop) { // estrae il minimo
    if (minHeap->size <= 0) {
        return;
    }

    *minEntryPop = minHeap->heapEntry[0];

    minHeap->size--;
    HeapEntry last = minHeap->heapEntry[minHeap->size];
    int index = 0;

    int left = leftHeap(index);

    while( left<minHeap->size){
        int right = rightHeap(index);
        int child = (right < minHeap->size && minHeap->heapEntry[right].distance < minHeap->heapEntry[left].distance)
                ? right : left;
        if (minHeap->heapEntry[child].distance >= last.distance) {
            break;
        }
        minHeap->heapEntry[index] = minHeap->heapEntry[child];
        index = child;

        left = leftHeap(index);
    }

    minHeap->heapEntry[index] = last;
}




static inline void pushMinHeap(MinHeap* minHeap, HeapEntry* heapEntry) {
    if (minHeap->size >= SIZE_MIN_HEAP) {
        return;
    }

    int index = minHeap->size++;

    while (index>0) {
        int parent = parentHeap(index);
        if (minHeap->heapEntry[parent].distance <=  heapEntry->distance) {
            break;
        }
        
        minHeap->heapEntry[index] = minHeap->heapEntry[parent];
        index = parent;
    }
    minHeap->heapEntry[index].distance =  heapEntry->distance;
    minHeap->heapEntry[index].indexVisited =  heapEntry->indexVisited;
} 

void freeMinHeap(MinHeap* minHeap){
    if (minHeap != NULL) {
        if (minHeap->heapEntry != NULL) {
            free(minHeap->heapEntry); 
        }
        free(minHeap);
    }
}

inline bool isHeapEmpty(MinHeap* minHeap){
    return (minHeap->size == 0);     //restituisce 1 se vuoto
}


void insertCache (CacheMap* map, int xs, int ys, int xd, int yd, int cost ){

    int index = hashCacheFunct(xs);

    //cancellazione entry vecchie
    CacheEntry* prev = NULL;
    CacheEntry* curr = map->bucket[index];
    while (curr!= NULL){ //se lista non vuota
        if (curr->version != globalVersion){
            CacheEntry* delNode = curr;
            if (prev == NULL){
                map->bucket[index] = curr->next;
            }

            curr = curr->next;
            free(delNode);
        }
        else{
            prev = curr;
            curr = curr->next;
        }
    }

    CacheEntry* newEntry = malloc(sizeof(CacheEntry)); //creazione nuova Entry
    if (newEntry!= NULL){
        newEntry->x_start = xs;
        newEntry->y_start = ys;
        newEntry->x_dest = xd;
        newEntry->y_dest = yd;
        newEntry->cost = cost;
        newEntry->version = globalVersion;
        newEntry->next = map->bucket[index];
        map->bucket[index] = newEntry;
    }
}

CacheEntry* findCache(CacheMap* pathCache, int xs, int ys, int xd, int yd){

    int index = hashCacheFunct(xs);
    CacheEntry* curr = pathCache->bucket[index];
    
    while(curr!= NULL){
        if(curr->version == globalVersion && curr->x_start == xs && curr->y_start == ys && 
            curr->x_dest == xd && curr->y_dest == yd ){
                return curr;
            }
        curr = curr->next;
    }
    return NULL;
}


CacheMap* createHashMap(){
    CacheMap* map = malloc(sizeof(CacheMap));
    if (map!= NULL){
        map->bucket = calloc(SIZE_CACHE, sizeof(CacheEntry*));
        if (map->bucket == NULL){
            free(map);
            return NULL;
        }
    }
    return map;
}

void freeCacheMap(CacheMap* map){ //CANCELLA SOLO CONTENUTI
    if (map == NULL) return;

    for (int i = 0; i< SIZE_CACHE; i++){
        CacheEntry* curr = map->bucket[i];

        while (curr!= NULL){
            CacheEntry* next = curr->next;
            free(curr);  // libero il nodo
            curr = next;
        }
        map->bucket[i] = NULL;
    }
}

// FUNZIONI PRINCIPALI (richieste da specifica)

void init(int colMax, int rowMax){
    if (COL_MAX!=0 && ROW_MAX != 0){ // pulizia strutture dati esistenti
        if (cacheMap!= NULL){
            freeCacheMap(cacheMap);
        }

        for (int i = 0; i < SIZE_MAIN_HASH; i++){
            hexMap[i] = NULL;
        }    

    }

    COL_MAX = colMax;
    ROW_MAX = rowMax;
    printf("OK\n");
}

void change_cost(int x_center, int y_center, int v, int raggio){
    if (!isHexValid(x_center, y_center)|| raggio == 0 || v < -10 || v> 10){
        printf("KO\n");
        return;
    }

    globalVersion++;

    for (int i = max( 0, x_center - (raggio-1)); i <= min (x_center+ (raggio-1), COL_MAX-1); i++){
        for (int j = max(0, y_center - (raggio-1)) ; j <= min(y_center + (raggio-1), ROW_MAX-1); j++){ 
            int distance = distHex(x_center, y_center, i, j);
            if (distance < raggio) {
                // calcola delta
                int raggio_offset = v * (raggio - distance);
                int delta = raggio_offset / raggio - (raggio_offset < 0 && raggio_offset % raggio?1:0);

                // cambia costoTerra
                // accedi a costo dell'esagono in tabella hex e modifica costo, se non presente crea con costo incrementato di 1+ delta

                Hex* hashEdit = findMainMap( i, j);
                if(hashEdit == NULL){
                    int newCost =  max(0, min(100, 1 + delta)); // creazione del nodo con costo 
                    insertMainMap(i, j, newCost);
                }

                else{
                    hashEdit->landCost = max(0, min (100, hashEdit->landCost + delta)); //aggiornamento costo
                }
            }
        }
    }
    printf("OK\n");
}

void toggle_air_route(int x_start, int y_start, int x_dest, int y_dest){
    if(!isHexValid(x_start, y_start) || !isHexValid(x_dest, y_dest)){
        printf("KO\n");
        return;
    }

    Hex* hashStart = findMainMap( x_start, y_start);

    if(hashStart == NULL){ //non presente -> creazione
        hashStart = insertMainMap( x_start, y_start, 1);
        if(hashStart == NULL){
            return;
        }
    }
    //TROVATO -> (il controllo di max 5 è in delete insert)
    deleteInsertRoute(&(hashStart->airRoutes), x_dest, y_dest, &(hashStart->countRoutes)); //funzione stampa ok o ko
    globalVersion++;
    
}

void travel_cost(int x_start,int y_start,int x_dest,int y_dest){
    if(!isHexValid(x_start, y_start) || !isHexValid(x_dest, y_dest)){
        printf("-1\n");
        return;
    }

    if(x_start == x_dest && y_start == y_dest){
        printf("0\n");
        return;
    }

    Hex* hashStart = findMainMap( x_start, y_start);
    if(hashStart!=NULL){ //hex esiste in hash
        if( hashStart->landCost == 0){
            printf("-1\n");
            return;
        }
    }

    CacheEntry* cachedPath = findCache(cacheMap, x_start, y_start, x_dest, y_dest);
    if (cachedPath!=NULL){
        printf("%d\n", cachedPath->cost);
        return;
    }

    //calcolo del costo

    //INIZIALIZZA DIJKSTRA
    int totNodi = COL_MAX*ROW_MAX;
    unsigned int* visited = malloc(sizeof(int)*totNodi);  
    bool* processed = malloc(sizeof(bool)*totNodi); 
    MinHeap* queue = createMinHeap(SIZE_MIN_HEAP); 
    
    // CONTROLLO ALLOCAZIONE MEMORIA
    if (visited == NULL || processed == NULL || queue == NULL) {
        if (visited) free(visited);
        if (processed) free(processed);
        if (queue) freeMinHeap(queue);
        return;
    }
    
    for (int i = 0; i < totNodi; i++){
        visited[i] = INF_POS;
        processed[i] = false; 
    }
    
    HeapEntry newEntry = {xyTOlinear(x_start, y_start), 0};
    pushMinHeap(queue, &newEntry);

    visited[xyTOlinear(x_start, y_start)] = 0;
    

    //passo Dijsktra
    while(!isHeapEmpty(queue)){

        HeapEntry poppedHex = {0, 0};
        popMinHeap(queue, &poppedHex);   //estrai poppedHex da heap
        
        if (processed[poppedHex.indexVisited]) { // CONTROLLO NODO GIÀ PROCESSATO con array booleano
            continue; //->prossima pop
        }
        

        processed[poppedHex.indexVisited] = true;
        
        int popped_x = linTOx(poppedHex.indexVisited);
        int popped_y = linTOy(poppedHex.indexVisited);
        
        if ( popped_x == x_dest && popped_y == y_dest){
            printf("%d\n", visited[poppedHex.indexVisited] );

            insertCache(cacheMap, x_start, y_start, x_dest, y_dest,  visited[poppedHex.indexVisited] );
            free(visited); free(processed);  freeMinHeap(queue);
            return;
        }

        Hex* currentHex = findMainMap( popped_x, popped_y);
    
        int stepCost = currentHex ? currentHex->landCost : 1;


        if (stepCost == 0){continue; }

        int vicini[11][2];
        int countNear = getNearHex(popped_x, popped_y, currentHex, vicini);

        for (int i = 0; i < countNear; i++){
            int nearIndex = xyTOlinear(vicini[i][0], vicini[i][1]);
            
            if (!processed[nearIndex]) {
                int newCost = stepCost + visited[poppedHex.indexVisited];
                if (newCost <  visited[nearIndex]){
                        visited[nearIndex] = newCost;
                        HeapEntry entryVicino = {nearIndex, newCost};
                        pushMinHeap(queue, &entryVicino);
                    }
            }

        }
    }
    
    free(visited);
    free(processed);
    freeMinHeap(queue);
    printf("-1\n");  //nodo irraggiungibile
    return;
}


int main(){
    cacheMap = createHashMap();

    char cmd[17];

    while(scanf("%16s", cmd) != EOF){
        if(strcmp(cmd, "init") == 0){
            int col, row;
            if (scanf("%d %d", &col, &row) == 2) {
                init(col, row);
            }
        } else if (strcmp(cmd, "change_cost") == 0) {
            int x_center, y_center, v, raggio;
            if (scanf("%d %d %d %d", &x_center, &y_center, &v, &raggio) == 4) {
                change_cost(x_center, y_center, v, raggio);
            }
        } else if (strcmp(cmd, "travel_cost") == 0) {
            int xp, yp, xd, yd;
            if (scanf("%d %d %d %d", &xp, &yp, &xd, &yd) == 4) {
                travel_cost(xp, yp, xd, yd);
            }
        } else if (strcmp(cmd, "toggle_air_route") == 0) {
            int x1, y1, x2, y2;
            if (scanf("%d %d %d %d", &x1, &y1, &x2, &y2) == 4) {
                toggle_air_route(x1, y1, x2, y2);
            }            
        }

        int c;
        do {
            c = getchar();
        } while (c != '\n' && c != EOF);

    }

    return 0;
}

