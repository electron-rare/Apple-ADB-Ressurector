/**
 * @file dac_cv_manager_h7a3.h
 * @brief Gestionnaire DAC CV pour STM32H7A3
 * @part of Apple-ADB-Ressurector-H7A3
 */

#ifndef DAC_CV_MANAGER_H7A3_H
#define DAC_CV_MANAGER_H7A3_H

#ifdef STM32H7A3xx

#include <stdint.h>
#include <stdbool.h>

// Constantes DAC H7A3
#define DAC_CV1_CHANNEL DAC_CHANNEL_1
#define DAC_CV2_CHANNEL DAC_CHANNEL_2
#define CV_CENTER_VALUE 2047
#define CV_MAX_VALUE 4095
#define CV_MIN_VALUE 0

// Variables partagées H7A3
extern uint16_t current_cv1_value;
extern uint16_t current_cv2_value;

// Fonctions DAC H7A3
void dac_cv_init(void);
void dac_cv_write_direct(uint32_t channel, uint16_t value);
void dac_cv_reset_values(void);
void dac_cv_get_values(uint16_t* cv1, uint16_t* cv2);

#endif // STM32H7A3xx

#endif // DAC_CV_MANAGER_H7A3_H
