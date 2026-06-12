#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/sensor.h>

#define STACK_SIZE 1024
#define PRIORITY 5

// ADC
#define ADC_RESOLUTION       12
#define ADC_GAIN             ADC_GAIN_1
#define ADC_REFERENCE        ADC_REF_INTERNAL
#define ADC_ACQUISITION_TIME ADC_ACQ_TIME_DEFAULT
#define ADC_CHANNEL_ID       0
#define ADC_VREF_MV          3300

// Acelerômetro
static const struct device *const accel = DEVICE_DT_GET(DT_NODELABEL(mma8451q));
static int16_t sample_buffer;

// LED
#define LED_C_NODE DT_ALIAS(led1)
static const struct gpio_dt_spec ledc = GPIO_DT_SPEC_GET(LED_C_NODE, gpios);

// Botão (PTA4)
static const struct gpio_dt_spec button = {
    .port = DEVICE_DT_GET(DT_NODELABEL(gpioa)),
    .pin  = 4,
    .dt_flags = 0,
};

static struct gpio_callback button_cb_data;

// Modo de exibição
enum modo_exibicao {
    MODO_ADC,
    MODO_COMPLETO
};

volatile enum modo_exibicao modo_atual = MODO_COMPLETO;

// ISR do botão
void buttonIsr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
    if (modo_atual == MODO_ADC) {
        modo_atual = MODO_COMPLETO;
    } else {
        modo_atual = MODO_ADC;
    }
    gpio_pin_toggle_dt(&ledc);
    printk("Modo alternado para: %s\n",
           modo_atual == MODO_ADC ? "ADC" : "COMPLETO");
}

// Thread ADC
void ADC(void *arg1, void *arg2, void *arg3)
{
    const struct device *adc_dev = DEVICE_DT_GET(DT_NODELABEL(adc0));

    if (!device_is_ready(adc_dev)) {
        printk("ADC não está pronto\n");
        return;
    }

    struct adc_channel_cfg channel_cfg = {
        .gain             = ADC_GAIN,
        .reference        = ADC_REFERENCE,
        .acquisition_time = ADC_ACQUISITION_TIME,
        .channel_id       = ADC_CHANNEL_ID,
        .differential     = 0,
    };

    if (adc_channel_setup(adc_dev, &channel_cfg) != 0) {
        printk("Erro ao configurar canal ADC\n");
        return;
    }

    struct adc_sequence sequence = {
        .channels    = BIT(ADC_CHANNEL_ID),
        .buffer      = &sample_buffer,
        .buffer_size = sizeof(sample_buffer),
        .resolution  = ADC_RESOLUTION,
    };

    while (1) {
        int err = adc_read(adc_dev, &sequence);
        if (err != 0) {
            printk("Falha na leitura do ADC: %d\n", err);
        } else {
            int32_t mv = sample_buffer;
            adc_raw_to_millivolts(ADC_VREF_MV, ADC_GAIN, ADC_RESOLUTION, &mv);
            printk("ADC: %d (raw), %d mV\n", sample_buffer, mv);
        }
        k_sleep(K_MSEC(500));
    }
}

// Thread Acelerômetro
void Acelerometro(void *arg1, void *arg2, void *arg3)
{
    struct sensor_value accel_x, accel_y, accel_z;
    int ret;
    uint32_t tempo_ms = 0;

    printk("\n========================================\n");
    printk("  FRDM-KL25Z - Acelerometro MMA8451Q\n");
    printk("========================================\n");
    printk("I2C0: PTE24 (SCL), PTE25 (SDA)\n");
    printk("========================================\n\n");

    if (!device_is_ready(accel)) {
        printk("ERRO: Acelerometro nao esta pronto!\n");
        return;
    }

    printk("Acelerometro inicializado com sucesso!\n");
    printk("Iniciando leituras a cada 1000ms...\n\n");

    while (1) {
        ret = sensor_sample_fetch(accel);

        if (modo_atual == MODO_COMPLETO) {
            if (ret) {
                printk("Erro ao ler sensor: %d\n", ret);
            } else {
                sensor_channel_get(accel, SENSOR_CHAN_ACCEL_X, &accel_x);
                sensor_channel_get(accel, SENSOR_CHAN_ACCEL_Y, &accel_y);
                sensor_channel_get(accel, SENSOR_CHAN_ACCEL_Z, &accel_z);

                printk("T: %u, X: %d.%06d, Y: %d.%06d, Z: %d.%06d\r\n",
                       tempo_ms,
                       accel_x.val1, abs(accel_x.val2),
                       accel_y.val1, abs(accel_y.val2),
                       accel_z.val1, abs(accel_z.val2));
            }
            tempo_ms += 1000;
        }

        k_sleep(K_MSEC(1000));
    }
}

K_THREAD_DEFINE(adc_tid,  STACK_SIZE, ADC,          NULL, NULL, NULL, PRIORITY, 0, 0);
K_THREAD_DEFINE(acel_tid, STACK_SIZE, Acelerometro, NULL, NULL, NULL, PRIORITY, 0, 0);

void main(void)
{
    printk("Main iniciou - Configurando periféricos...\n");

    if (!device_is_ready(ledc.port)) {
        printk("Erro: LED GPIO não pronto.\n");
        return;
    }
    gpio_pin_configure_dt(&ledc, GPIO_OUTPUT_INACTIVE);  // ← fix principal
    if (!device_is_ready(button.port)) {
        printk("Erro: Button GPIO não pronto.\n");
        return;
    }
    gpio_pin_configure(button.port, button.pin, GPIO_INPUT | GPIO_PULL_UP);
    gpio_pin_interrupt_configure(button.port, button.pin, GPIO_INT_EDGE_FALLING);
    gpio_init_callback(&button_cb_data, buttonIsr, BIT(button.pin));
    gpio_add_callback(button.port, &button_cb_data);

    printk("Sistema pronto. Modo inicial: COMPLETO\n");
    printk("Pressione o botao (PTA4) para alternar modos.\n");

    while (1) {
        k_sleep(K_MSEC(2000));
    }
}
