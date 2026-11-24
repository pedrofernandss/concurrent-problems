#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>

#define PAC 10  
#define PBD 5   

pthread_barrier_t barrier;  

void * func_pac(void *arg) {
  int myid = *(int *)(arg);
  int n = 1;
  while(n-- >0){
     printf("A"); // PASSO 1 - Executa todos os A - 10 threads
    pthread_barrier_wait(&barrier); // PASSO 2 - Chego com as 10 threads faltando e acordo todas
    pthread_barrier_wait(&barrier); // PASSO 3 - Seguro 10 threads e fico esperando mais 5 para poder liberar
     printf("C"); // PASSO 5 - Executo todos os C
    pthread_barrier_wait(&barrier); // PASSO 6 - Chego com as 10 threads faltando e acordo todas
  }
}

void * func_pbd(void *arg) {
  int myid = *(int *)(arg);
  int n = 1;
  while(n-- > 0){
   pthread_barrier_wait(&barrier); // PASSO 1 - Seguro 5 threads e fico esperando mais 10 para poder liberar
    printf("B"); // PASSO 3 - Executo todos os B - 5 threads
   pthread_barrier_wait(&barrier); // PASSO 4  - Chego com as 5 threads faltando (DO PASSO 3) e acordo todas
   pthread_barrier_wait(&barrier); // PASSO 5 - Seguro 5 threads e fico esperando mais 10 para poder liberar
    printf("D"); // PASSO 7 - Executo todos os D
  }
}


int main(int argc, char *argv[]) {
  
  pthread_t pacId[PAC];
  pthread_t pbdId[PBD];

  pthread_barrier_init(&barrier, NULL, PAC+PBD);


  int * id;
  int i;
  for (i = 0; i < PAC; i++){
     id = (int *) malloc(sizeof(int));
     *id = i;
     pthread_create(&pacId[i], NULL, func_pac, (void *) (id));

  }
  for (i = 0; i < PBD; i++){
     id = (int *) malloc(sizeof(int));
     *id = i;
     pthread_create(&pbdId[i], NULL, func_pbd, (void *) (id));

  }


  for (i = 0; i < PAC; i++){
       if(pthread_join(pacId[i], NULL)){
          printf("\n ERROR joining thread");
          exit(1);
       }
  }


  for (i = 0; i < PBD; i++){
       if(pthread_join(pbdId[i], NULL)){
          printf("\n ERROR joining thread");
          exit(1);
       }
  }

  printf("\nBye!\n");
}


