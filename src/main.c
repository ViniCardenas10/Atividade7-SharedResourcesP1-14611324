#include <zephyr/kernel.h>
#include <zephyr/device.h>

#define STACK_SIZE 1024
#define PRIORITYALTA 4
#define PRIORITYBAIXA 5
#define ESPERAPADEIRO 1000
#define ESPERACLIENTE 1500

volatile int saldo_vitrine = 0;  
K_MUTEX_DEFINE(vitrine_mutex);

// Thread Padeiro
void padeiro(void *arg1, void *arg2, void *arg3)
{
    while (1) {
        k_sleep(K_MSEC(ESPERAPADEIRO));
        k_mutex_lock(&vitrine_mutex,K_FOREVER);
        saldo_vitrine++;
        printk("Padeiro fez pao\n");
        printk("Numero de paes: %d\n", saldo_vitrine);
        k_mutex_unlock(&vitrine_mutex);
    }
}

// Thread Cliente
void cliente(void *arg1, void *arg2, void *arg3)
{
    
    while (1) {
        k_sleep(K_MSEC(ESPERACLIENTE));
        k_mutex_lock(&vitrine_mutex,K_FOREVER);
        saldo_vitrine--;
        printk("Cliente Comprou\n");
        printk("Numero de paes: %d\n", saldo_vitrine);
        k_mutex_unlock(&vitrine_mutex);
    }
}

K_THREAD_DEFINE(cliente_tid,  STACK_SIZE, cliente, NULL, NULL, NULL, PRIORITYALTA, 0, 0);
K_THREAD_DEFINE(padeiro_tid, STACK_SIZE, padeiro, NULL, NULL, NULL, PRIORITYBAIXA, 0, 0);

void main(void)
{
    while (1) {
        k_sleep(K_MSEC(100));
    }
}
