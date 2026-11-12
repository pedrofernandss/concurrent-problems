#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdbool.h>
#include <time.h>
#include <unistd.h>

#define MAX_RESERVAS 10
#define TEMPO_EXPIRACAO 10

// Enumeração dos possíveis estados de uma reserva
typedef enum {
    LIVRE,
    PENDENTE,
    CONFIRMADA,
    CANCELADA,
    EXPIRADA
} EstadoReserva;

// Estrutura de dado de uma reserva
typedef struct {
    int id;
    int quantidade;
    int cliente_id;
    EstadoReserva estado;
    time_t prazo_expiracao;
} Reserva;

// Estrutura de dado de um cliente
typedef struct {
    int id;
    int quantidade_desejada;
} Cliente;

// Variáveis do estoque
int estoque_total;
int estoque_vendido;
int estoque_reservado;
void *realizar_compra(void *arg);
void *monitorar_reservas(void *arg);

// Variáveis das reservas
Reserva reservas[MAX_RESERVAS];
int quantidade_reservas;
int proximo_id_reserva;

// Controle do sistema
bool encerrar;

// Mecanismos de sincronização
pthread_mutex_t mutex;
pthread_cond_t cond_estoque_disponivel;
sem_t vagas_pagamento;

// Inicialização do sistema
void iniciar_sistema_ecommerce() {
    srand(time(NULL));

    estoque_total = 5 + rand() % 16; // Defino o estoque inicial total disponível de maneira aleatória, mas entre 5 à 20 unidades
    estoque_reservado = 0;
    estoque_vendido = 0;

    quantidade_reservas = 0;
    proximo_id_reserva = 1; 
    encerrar = false;

    for (int i = 0; i < MAX_RESERVAS; i++) {
        reservas[i].id = 0;
        reservas[i].quantidade = 0;
        reservas[i].estado = LIVRE;
        reservas[i].prazo_expiracao = 0;
    }
}

// Inicialização dos mecanismos de sincronização
void iniciar_ferramentas_sincronizacao() {
    pthread_mutex_init(&mutex, NULL);
    pthread_cond_init(&cond_estoque_disponivel, NULL);
    sem_init(&vagas_pagamento, 0, 2);
}

int reservar_estoque(int cliente_id, int quantidade) {
    pthread_mutex_lock(&mutex);
        
        while (quantidade > estoque_total - estoque_reservado - estoque_vendido) { // A quantidade solicitada é maior que a disponível? Se sim, aguardo surgir estoque. Se não, vou comprar
            if (quantidade > estoque_total - estoque_vendido) { // Verifica se a quantidade solicitada é impossível de atender mesmo que o pendente expire e volte
                pthread_mutex_unlock(&mutex); // Libero o mutex
                return -1; // Não consigo fazer a compra
            }
            pthread_cond_wait(&cond_estoque_disponivel, &mutex); // Aguarda até que exista estoque disponivel suficiente -> caso alguma reserva expire
        }
    
        // Cria uma nova reserva
        int indice = quantidade_reservas;

        reservas[indice].id = proximo_id_reserva++;
        reservas[indice].cliente_id = cliente_id;
        reservas[indice].quantidade = quantidade;
        reservas[indice].estado = PENDENTE;
        reservas[indice].prazo_expiracao = time(NULL) + TEMPO_EXPIRACAO;

        quantidade_reservas++;
        estoque_reservado += quantidade;

        printf("Cliente %d criou a Reserva %d: %d unidades.\n", cliente_id, reservas[indice].id, quantidade);
    pthread_mutex_unlock(&mutex);

    return reservas[indice].id;
}

void finalizar_reserva(int id_reserva, EstadoReserva novo_estado) {
  pthread_mutex_lock(&mutex);
  
      // Se o pagamento foi feito depois do prazo, a reserva expira e as quantidades voltam ao estoque
      if (novo_estado == CONFIRMADA && time(NULL) >= reservas[id_reserva - 1].prazo_expiracao) {
        novo_estado = EXPIRADA;
      }
      
      int quantidade = reservas[id_reserva-1].quantidade;
      estoque_reservado -= quantidade; // Libera as unidades que estavam reservadas para voltar ao estoque
      
      if (novo_estado == CONFIRMADA) { // Se a reserva foi confirmada, acrescento as unidades como vendidas
        estoque_vendido += quantidade;
      }
      
      reservas[id_reserva-1].estado = novo_estado; // Atualiza o estado da reserva
      printf("Reserva %d finalizada. Estado: ", id_reserva);

      if (novo_estado == CONFIRMADA) {
          printf("CONFIRMADA\n");
      } else if (novo_estado == CANCELADA) {
          printf("CANCELADA\n");
      } else if (novo_estado == EXPIRADA) {
          printf("EXPIRADA\n");
      }
      
      pthread_cond_broadcast(&cond_estoque_disponivel); // Avisa os clientes que estão esperando por estoque que tem mais disponível

  pthread_mutex_unlock(&mutex);

};

void processar_pagamento(int id_reserva){
  sem_wait(&vagas_pagamento);
      pthread_mutex_lock(&mutex);
          if (time(NULL) >= reservas[id_reserva-1].prazo_expiracao) { // Verifica se o prazo da reserva já expirou
              pthread_mutex_unlock(&mutex);
              finalizar_reserva(id_reserva, EXPIRADA); // Altera o status da reserva para expirada
              sem_post(&vagas_pagamento); // Adiciona mais uma permissão para pagamento
              return;
          }

          printf("Processando pagamento da reserva %d...\n", id_reserva);
      pthread_mutex_unlock(&mutex);
      
      sleep(2); // Simula o tempo necessário para processar o pagamento
      
      finalizar_reserva(id_reserva, CONFIRMADA); // Altera o status da reserva para confirmada
  sem_post(&vagas_pagamento); // Libera a vaga para outro pagamento
};

void *realizar_compra(void *arg) {
    Cliente *cliente = (Cliente *) arg;

    printf("Cliente %d deseja comprar %d unidades.\n", cliente->id, cliente->quantidade_desejada);

    int id_reserva = reservar_estoque(cliente -> id, cliente -> quantidade_desejada);

    if (id_reserva == -1) {
        printf("Cliente %d não conseguiu realizar a reserva.\n", cliente->id);
        return NULL;
    }

    processar_pagamento(id_reserva);

    return NULL;
}

void *monitorar_reservas(void *arg) {
    while (true) {
        
        pthread_mutex_lock(&mutex);
          if (encerrar) { // Realizo a leitura da variável para ver se preciso encerrar o programa
            break;
          };
        pthread_mutex_unlock(&mutex);

        for (int i = 0; i < quantidade_reservas; i++) {
            pthread_mutex_lock(&mutex);
              bool expirou = reservas[i].estado == PENDENTE && time(NULL) >= reservas[i].prazo_expiracao;
              int id = reservas[i].id;
            pthread_mutex_unlock(&mutex);

            if (expirou) {
                finalizar_reserva(id, EXPIRADA);
            }
        }

        sleep(1);
    }

    return NULL;
}

// Criação das threads
void iniciar_threads(pthread_t clientes[], pthread_t *monitor_reservas,
                     Cliente dados_clientes[]) {

    for (int i = 0; i < 10; i++) {
        dados_clientes[i].id = i + 1;
        dados_clientes[i].quantidade_desejada = 1 + rand() % 5;
    }

    pthread_create(monitor_reservas, NULL, monitorar_reservas, NULL);

    for (int i = 0; i < 10; i++) {
        pthread_create(&clientes[i], NULL, realizar_compra, &dados_clientes[i]);
    }
}

void finalizar_sistema(pthread_t clientes[], pthread_t monitor_reservas) {

    // Aguarda todos os clientes terminarem suas compras
    for (int i = 0; i < 10; i++) {
        pthread_join(clientes[i], NULL);
    }

    
    pthread_mutex_lock(&mutex);
      encerrar = true; // Escrevo na var. compartilhada para sinalizar ao monitor que o programa deve encerrar
      pthread_cond_broadcast(&cond_estoque_disponivel); // Acorda todos as threads que estavam aguardando estoque
    pthread_mutex_unlock(&mutex);

    // Aguarda o monitor terminar
    pthread_join(monitor_reservas, NULL);

    // Destrói os mecanismos de sincronização
    pthread_mutex_destroy(&mutex);
    pthread_cond_destroy(&cond_estoque_disponivel);
    sem_destroy(&vagas_pagamento);
}

// Programa principal
int main(void) {

    pthread_t clientes[10];
    pthread_t monitor_reservas;
    Cliente dados_clientes[10];

    iniciar_sistema_ecommerce();

    printf("Estoque inicial: %d\n", estoque_total);

    iniciar_ferramentas_sincronizacao();

    iniciar_threads(clientes, &monitor_reservas, dados_clientes);

    finalizar_sistema(clientes, monitor_reservas);

    return 0;
}
