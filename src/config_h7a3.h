/**
 * @file config_h7a3.h
 * @brief Configuration matérielle STM32H7A3 pour Apple ADB Ressurector
 * @part of Apple-ADB-Ressurector-H7A3
 * 
 * @date 2025
 * @author Clément SAILLANT  
 * @license GNU GPL v3
 */

#ifndef CONFIG_H7A3_H
#define CONFIG_H7A3_H

#ifdef STM32H7A3xx

// Configuration système H7A3
#define H7A3_SYSTEM_CLOCK_HZ    480000000  // 480MHz
#define H7A3_APB1_CLOCK_HZ      120000000  // 120MHz
#define H7A3_APB2_CLOCK_HZ      120000000  // 120MHz

// Configuration DAC H7A3 (identique F303 pour compatibilité)
#define DAC_H7A3_INSTANCE       DAC1
#define DAC_H7A3_CV1_PIN        GPIO_PIN_4    // PA4
#define DAC_H7A3_CV1_PORT       GPIOA
#define DAC_H7A3_CV2_PIN        GPIO_PIN_5    // PA5  
#define DAC_H7A3_CV2_PORT       GPIOA
#define DAC_H7A3_RESOLUTION     12            // 12-bit (extensible 16-bit)
#define DAC_H7A3_VREF           3.3f          // Tension de référence

// Configuration Timer H7A3 (utilisation timers avancés)
#define TIMER_H7A3_MAIN         TIM1          // Timer principal modulation
#define TIMER_H7A3_DEBUG        TIM8          // Timer debug (ou TIM1 si TIM8 indisponible)
#define TIMER_H7A3_FREQ_MAIN    1000          // 1kHz modulation principale
#define TIMER_H7A3_FREQ_DEBUG   20            // 20Hz debug processing

// Configuration GPIO H7A3
// LED status (Nucleo H7A3 standard)
#define LED_H7A3_PIN            GPIO_PIN_0    // PB0 (LED verte Nucleo)
#define LED_H7A3_PORT           GPIOB

// Bouton utilisateur (Nucleo H7A3 standard)  
#define BUTTON_H7A3_PIN         GPIO_PIN_13   // PC13 (Bouton bleu Nucleo)
#define BUTTON_H7A3_PORT        GPIOC

// Configuration UART H7A3 (Serial)
#define UART_H7A3_INSTANCE      USART3        // UART Nucleo ST-Link
#define UART_H7A3_BAUDRATE      115200
#define UART_H7A3_TX_PIN        GPIO_PIN_8    // PD8
#define UART_H7A3_TX_PORT       GPIOD
#define UART_H7A3_RX_PIN        GPIO_PIN_9    // PD9
#define UART_H7A3_RX_PORT       GPIOD

// Configuration USB H7A3 (optionnel pour HID)
#define USB_H7A3_HS_ENABLE      1             // USB High Speed
#define USB_H7A3_DP_PIN         GPIO_PIN_12   // PA12
#define USB_H7A3_DP_PORT        GPIOA
#define USB_H7A3_DM_PIN         GPIO_PIN_11   // PA11  
#define USB_H7A3_DM_PORT        GPIOA

// Configuration DMA H7A3 (pour DAC haute performance)
#define DMA_H7A3_DAC_STREAM     DMA1_Stream0
#define DMA_H7A3_DAC_CHANNEL    DMA_REQUEST_DAC1_CH1

// Configuration Cache H7A3
#define CACHE_H7A3_ENABLE_I     1             // Cache Instructions
#define CACHE_H7A3_ENABLE_D     1             // Cache Données  
#define CACHE_H7A3_LINE_SIZE    32            // Taille ligne cache

// Configuration MPU H7A3 (Memory Protection Unit)
#define MPU_H7A3_ENABLE         0             // Désactivé par défaut
#define MPU_H7A3_REGIONS        8             // Nombre régions disponibles

// Configuration FPU H7A3
#define FPU_H7A3_ENABLE         1             // Unité virgule flottante
#define FPU_H7A3_DOUBLE_PREC    1             // Double précision

// Configuration Debug H7A3  
#define DEBUG_H7A3_DWT_ENABLE   1             // Data Watchpoint Trace
#define DEBUG_H7A3_ITM_ENABLE   1             // Instrumentation Trace Macrocell
#define DEBUG_H7A3_SWO_ENABLE   1             // Single Wire Output

// Macros utilitaires H7A3
#define H7A3_CYCLES_TO_US(cycles) ((float)(cycles) / (H7A3_SYSTEM_CLOCK_HZ / 1000000.0f))
#define H7A3_US_TO_CYCLES(us)     ((uint32_t)((us) * (H7A3_SYSTEM_CLOCK_HZ / 1000000.0f)))

// Configuration spécifique CV/GATE H7A3
#define CV_H7A3_SAMPLE_RATE     1000          // 1kHz (vs 100Hz F303)
#define CV_H7A3_BUFFER_SIZE     64            // Buffer étendu (vs 32 F303)
#define CV_H7A3_DMA_ENABLE      0             // DMA pour DAC (optionnel)
#define CV_H7A3_INTERRUPT_PRIO  5             // Priorité interruption modulation

// Validation configuration
#if H7A3_SYSTEM_CLOCK_HZ != 480000000
#warning "H7A3: Fréquence système non optimale, performance réduite"
#endif

#if !CACHE_H7A3_ENABLE_I || !CACHE_H7A3_ENABLE_D
#warning "H7A3: Caches désactivés, performance significativement réduite"
#endif

#if CV_H7A3_SAMPLE_RATE < 1000
#warning "H7A3: Fréquence échantillonnage faible, sous-utilisation capacités H7A3"
#endif

// Structures de configuration H7A3
typedef struct {
    uint32_t system_clock_hz;
    uint32_t apb1_clock_hz;
    uint32_t apb2_clock_hz;
    bool cache_i_enabled;
    bool cache_d_enabled;
    bool fpu_enabled;
    bool dwt_enabled;
    uint16_t cv_sample_rate_hz;
    uint16_t debug_rate_hz;
} h7a3_config_t;

// Configuration par défaut H7A3
static const h7a3_config_t H7A3_DEFAULT_CONFIG = {
    .system_clock_hz = H7A3_SYSTEM_CLOCK_HZ,
    .apb1_clock_hz = H7A3_APB1_CLOCK_HZ,
    .apb2_clock_hz = H7A3_APB2_CLOCK_HZ,
    .cache_i_enabled = CACHE_H7A3_ENABLE_I,
    .cache_d_enabled = CACHE_H7A3_ENABLE_D,
    .fpu_enabled = FPU_H7A3_ENABLE,
    .dwt_enabled = DEBUG_H7A3_DWT_ENABLE,
    .cv_sample_rate_hz = CV_H7A3_SAMPLE_RATE,
    .debug_rate_hz = TIMER_H7A3_FREQ_DEBUG
};

// Fonctions utilitaires H7A3 (déclarations)
void h7a3_system_init(const h7a3_config_t* config);
void h7a3_cache_init(void);
void h7a3_dwt_init(void);
uint32_t h7a3_get_cpu_cycles(void);
float h7a3_cycles_to_us(uint32_t cycles);

#endif // STM32H7A3xx

#endif // CONFIG_H7A3_H
