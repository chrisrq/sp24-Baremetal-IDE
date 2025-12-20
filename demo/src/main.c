#include <stdint.h>
#include <stddef.h>
#include "hal_i2s_dsp25.h"
#include <riscv_vector.h>

// ==========================================
// CONFIGURATION
// ==========================================
#define BLOCK_SIZE       64   // Number of samples to process per loop iteration
#define FILTER_TAPS      16   // Length of the FIR filter kernel

#define SPEAKER_CHANNEL 2
#define MIC_CHANNEL 3

// TODO: Verify clocks and clockdiv. Stolen from dsp-24 bmarks
// https://github.com/ucb-bar/sp24-Baremetal-IDE/blob/dsp24-bmarks/i2s-test/src/main.c
i2s_params_t i2s_params_mic = {
    .tx_en       = 1,
    .rx_en       = 1,
    .bitdepth_tx = I2S_BITDEPTH_32,
    .bitdepth_rx = I2S_BITDEPTH_32,
    .clkgen      = 1,
    .dacen       = 0,
    .ws_len      = 3,
    .clkdiv      = 88,
    .tx_fp       = 0,
    .rx_fp       = 0,
    .tx_force_left = 0,
    .rx_force_left = 0
};

i2s_params_t i2s_params_speaker = {
  .tx_en       = 1,
  .rx_en       = 1,
  .bitdepth_tx = I2S_BITDEPTH_32,
  .bitdepth_rx = I2S_BITDEPTH_32,
  .clkgen      = 1,
  .dacen       = 1,
  .ws_len      = 3,
  .clkdiv      = 88,
  .tx_fp       = 0,
  .rx_fp       = 0,
  .tx_force_left = 0,
  .rx_force_left = 0
};

uint64_t target_frequency = 500000000l;

void app_init() {
    printf("In app_init\n");
  configure_pll(PLL, target_frequency/50000000, 0);
  set_all_clocks(CLOCK_SELECTOR, 1);

  UART_InitType UART_init_config;
  UART_init_config.baudrate = 115200;
  UART_init_config.mode = UART_MODE_TX_RX;
  UART_init_config.stopbits = UART_STOPBITS_2;
  uart_init(UART0, &UART_init_config);
  UART0->DIV = (target_frequency / 115200) - 1;
}

// ==========================================
// FILTER COEFFICIENTS
// ==========================================
int32_t coeffs[FILTER_TAPS] = { 
    1, 1, 1, 1, 1, 1, 1, 1, 
    1, 1, 1, 1, 1, 1, 1, 1 
};

// ==========================================
// GLOBAL BUFFERS
// ==========================================
uint64_t process_buffer[FILTER_TAPS - 1 + BLOCK_SIZE];
uint64_t output_buffer[BLOCK_SIZE];

// ==========================================
// HELPER: Vector FIR Implementation (RVV 1.0)
// ==========================================
void vector_fir_process(int32_t *input_full, int32_t *output, int32_t *kernel, size_t n_samples) {
    size_t avl = n_samples; // Application Vector Length
    int ptr = 0;            // Current offset in output

    while (avl > 0) {
        // 1. Configure Vector Length
        // PREFIX ADDED: __riscv_
        size_t vl = __riscv_vsetvl_e32m8(avl);

        // 2. Initialize Accumulator Vector to 0
        // PREFIX ADDED: __riscv_
        vint32m8_t v_acc = __riscv_vmv_v_x_i32m8(0, vl);

        // 3. Inner Loop: Convolution
        for (int k = 0; k < FILTER_TAPS; k++) {
            int32_t coeff = kernel[k];

            // Load input vector
            // PREFIX ADDED: __riscv_
            vint32m8_t v_in = __riscv_vle32_v_i32m8(&input_full[ptr + k], vl);

            // Multiply and Accumulate (Scalar * Vector)
            // PREFIX ADDED: __riscv_
            v_acc = __riscv_vmacc_vx_i32m8(v_acc, coeff, v_in, vl);
        }

        // 4. Store the result
        // PREFIX ADDED: __riscv_
        __riscv_vse32_v_i32m8(&output[ptr], v_acc, vl);

        // 5. Update pointers
        ptr += vl;
        avl -= vl;
    }
}

// ==========================================
// MAIN APP
// ==========================================
int main(void) {
    printf("In main\n");
    app_init();

    // 1. Initialize I2S
    config_I2S(SPEAKER_CHANNEL, &i2s_params_speaker);
    config_I2S(MIC_CHANNEL, &i2s_params_mic);
    printf("In intialized I2S\n");


    // 2. Initialize History Buffer
    for (int i = 0; i < FILTER_TAPS - 1; i++) {
        process_buffer[i] = 0;
    }

    // 3. Main Loop
    while (1) {
        // Pointer to where new data goes (after history)
        int32_t *current_input_ptr = &process_buffer[FILTER_TAPS - 1];
        
        // A. Read Block
        for (int i = 0; i < BLOCK_SIZE; i++) {
            uint64_t raw_sample = read_I2S_rx(MIC_CHANNEL, I2S_LEFT);
            current_input_ptr[i] = raw_sample;
        }

        // B. Process Block
        // vector_fir_process(process_buffer, output_buffer, coeffs, BLOCK_SIZE);

        // C. Write Block
        for (int i = 0; i < BLOCK_SIZE; i++) {
            write_I2S_tx(SPEAKER_CHANNEL, I2S_LEFT, (uint64_t)current_input_ptr[i]);
            write_I2S_tx(SPEAKER_CHANNEL, I2S_RIGHT, (uint64_t)current_input_ptr[i]); 
        }

        // D. Update History (Overlap-Save)
        for (int i = 0; i < FILTER_TAPS - 1; i++) {
            process_buffer[i] = current_input_ptr[BLOCK_SIZE - (FILTER_TAPS - 1) + i];
        }
    }

    return 0;
}