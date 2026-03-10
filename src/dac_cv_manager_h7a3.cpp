/**
 * @file dac_cv_manager_h7a3.cpp
 * @brief Implémentation gestionnaire DAC CV pour STM32H7A3
 * @part of Apple-ADB-Ressurector-H7A3
 */

#include "../include/dac_cv_manager_h7a3.h"

#ifdef STM32H7A3xx

#include <Arduino.h>
#include "stm32h7xx_hal.h"

// Variables globales DAC H7A3
uint16_t current_cv1_value = CV_CENTER_VALUE;
uint16_t current_cv2_value = CV_CENTER_VALUE;

static bool dac_initialized = false;

/**
 * @brief Initialise le DAC H7A3
 */
void dac_cv_init(void) {
    if (dac_initialized) return;
    
    // Configuration des pins DAC H7A3
    // PA4 - DAC1_OUT1 (CV1)
    // PA5 - DAC1_OUT2 (CV2)
    
    // Sur H7A3 réel, initialiser le DAC avec HAL
    // HAL_DAC_Init(&hdac1);
    
    // Valeurs initiales au centre
    current_cv1_value = CV_CENTER_VALUE;
    current_cv2_value = CV_CENTER_VALUE;
    
    dac_initialized = true;
    
    Serial.println("H7A3: DAC CV initialisé");
}

/**
 * @brief Écriture directe DAC H7A3
 */
void dac_cv_write_direct(uint32_t channel, uint16_t value) {
    // Limitation sécurité
    if (value > CV_MAX_VALUE) value = CV_MAX_VALUE;
    if (value < CV_MIN_VALUE) value = CV_MIN_VALUE;
    
    if (channel == DAC_CV1_CHANNEL) {
        current_cv1_value = value;
        // Sur H7A3 réel : HAL_DAC_SetValue(&hdac1, DAC_CHANNEL_1, DAC_ALIGN_12B_R, value);
    } else if (channel == DAC_CV2_CHANNEL) {
        current_cv2_value = value;
        // Sur H7A3 réel : HAL_DAC_SetValue(&hdac1, DAC_CHANNEL_2, DAC_ALIGN_12B_R, value);
    }
}

/**
 * @brief Reset des valeurs DAC au centre
 */
void dac_cv_reset_values(void) {
    dac_cv_write_direct(DAC_CV1_CHANNEL, CV_CENTER_VALUE);
    dac_cv_write_direct(DAC_CV2_CHANNEL, CV_CENTER_VALUE);
    
    Serial.println("H7A3: Valeurs DAC CV reset au centre");
}

/**
 * @brief Obtient les valeurs DAC actuelles
 */
void dac_cv_get_values(uint16_t* cv1, uint16_t* cv2) {
    if (cv1) *cv1 = current_cv1_value;
    if (cv2) *cv2 = current_cv2_value;
}

#endif // STM32H7A3xx
