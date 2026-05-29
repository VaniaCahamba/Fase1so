#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sthread.h>
#include <sthread_user.h>

#define NUM_CLIENTES 10
#define NUM_CAIXAS 2
#define MAX_FILA NUM_CLIENTES


// Monitores por fila
sthread_mon_t monitor[NUM_CAIXAS];

// Estruturas de fila e controle
int fila[NUM_CAIXAS] = {0};
int fila_head[NUM_CAIXAS] = {0};
int fila_tail[NUM_CAIXAS] = {0};
int fila_clientes[NUM_CAIXAS][MAX_FILA];
int cliente_sendo_atendido[NUM_CAIXAS] = {-1, -1};
int atendidos = 0;

// Retorna o índice da fila com menos clientes
int choose_queue() {
	return (fila[0] <= fila[1]) ? 0 : 1;
}

int is_queue_empty(int idx) {
	return fila_head[idx] == fila_tail[idx];
}

void enqueue(int idx, int cliente_id) {
	fila_clientes[idx][fila_tail[idx]++] = cliente_id;
	if (fila_tail[idx] >= MAX_FILA) fila_tail[idx] = 0;
}

int dequeue(int idx) {
	int cliente_id = fila_clientes[idx][fila_head[idx]++];
	if (fila_head[idx] >= MAX_FILA) fila_head[idx] = 0;
	return cliente_id;
}

void be_served(int tempo) {
	sthread_sleep(tempo); // Simula tempo de atendimento
	sthread_sleep(30);    // Espera antes de ir embora
}

void serve(int tempo) {
	sthread_sleep(tempo); // Simula tempo de atendimento
}

void *cliente(void *arg) {
	int id = *(int *)arg;
	free(arg);

	int minha_fila = choose_queue();

	sthread_monitor_enter(monitor[minha_fila]);
	fila[minha_fila]++;
	enqueue(minha_fila, id);

	printf("Cliente %d entrou na fila %d\n", id, minha_fila);
	while (cliente_sendo_atendido[minha_fila] != id) {
		sthread_monitor_wait(monitor[minha_fila]);
	}
	cliente_sendo_atendido[minha_fila] = -1;
	sthread_monitor_exit(monitor[minha_fila]);

	be_served(50 + id * 5);

	sthread_exit(NULL);
	return NULL;
}

void *funcionario(void *arg) {
	int id = *(int *)arg;
	free(arg);

	while (1) {
		int alvo = -1;

		if (!is_queue_empty(id)) {
			alvo = id;
		} else if (!is_queue_empty(1 - id)) {
			alvo = 1 - id;
		}

		if (alvo == -1) {
			if (atendidos >= NUM_CLIENTES) {
				sthread_exit(NULL);
			}
			sthread_yield();
			continue;
		}

		sthread_monitor_enter(monitor[alvo]);
		if (is_queue_empty(alvo)) {
			sthread_monitor_exit(monitor[alvo]);
			continue;
		}

		int cliente_id = dequeue(alvo);
		fila[alvo]--;
		cliente_sendo_atendido[alvo] = cliente_id;

		printf("Funcionario %d vai atender cliente %d da fila %d\n", id, cliente_id, alvo);
		sthread_monitor_signal(monitor[alvo]);
		sthread_monitor_exit(monitor[alvo]);

		serve(80);
		__sync_add_and_fetch(&atendidos, 1);
	}
}

int main() {
	sthread_init();

	for (int i = 0; i < NUM_CAIXAS; i++) {
		monitor[i] = sthread_monitor_init();
	}

	// Cria funcionários
	for (int i = 0; i < NUM_CAIXAS; i++) {
		int *id = malloc(sizeof(int));
		*id = i;
		sthread_create(funcionario, id, 2);
	}

	// Create customers
	for (int i = 0; i < NUM_CLIENTES; i++) {
		int *id = malloc(sizeof(int));
		*id = i;
		sthread_create(cliente, id, 7);
	}

	while (atendidos < NUM_CLIENTES) {
		sthread_yield();
	}

	printf("Todos os clientes foram atendidos.\n");
	return 0;
}

