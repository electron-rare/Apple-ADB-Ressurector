/**
 * @file dac_cv_manager.h
 * @brief Gestionnaire centralisé des sorties DAC, CV et GATE pour STM32F3
 * @part of Apple-ADB-Ressurector
 * 
 * @date 2025
 * @author Clément SAILLANT
 * @license GNU GPL v3
 */

#ifndef DAC_CV_MANAGER_H
#define DAC_CV_MANAGER_H

#include <stdint.h>
#include <stdbool.h>

#ifdef ARDUINO_ARCH_STM32

// Configuration des broches DAC pour STM32F3
#define DAC_CV1_CHANNEL DAC_CHANNEL_1          // PA4 - DAC1_OUT1
#define DAC_CV2_CHANNEL DAC_CHANNEL_2          // PA5 - DAC1_OUT2
#define GATE_PIN PA0                           // Pin numérique pour le signal GATE
#define CV_CENTER_VALUE 2047                   // Valeur centrale du DAC (1.65V)
#define CV_STEP_SIZE 8                         // Taille du pas pour les incréments CV
#define CV_MAX_VALUE 4095                      // Valeur maximale du DAC
#define CV_MIN_VALUE 0                         // Valeur minimale du DAC

/**
 * @brief Initialise le système DAC complet (DAC + CV + GATE + Modulation)
 */
void dac_cv_manager_init(void);

/**
 * @brief Ferme et désactive le système DAC
 */
void dac_cv_manager_deinit(void);

/**
 * @brief Écrit directement une valeur sur un canal DAC
 * @param channel Canal DAC (DAC_CHANNEL_1 ou DAC_CHANNEL_2)
 * @param value Valeur 12-bit (0-4095)
 */
void dac_cv_write_direct(uint32_t channel, uint16_t value);

/**
 * @brief Met à jour les valeurs CV avec accumulation (pour la souris)
 * @param offset_x Déplacement horizontal (-127 à +127)
 * @param offset_y Déplacement vertical (-127 à +127)
 */
void dac_cv_update_cumulative(int8_t offset_x, int8_t offset_y);

/**
 * @brief Démarre une transition portamento vers une valeur CV cible
 * @param cv_channel Canal CV (1 ou 2)
 * @param target_cv Valeur CV cible (0-4095)
 */
void dac_cv_start_portamento(uint8_t cv_channel, uint16_t target_cv);

/**
 * @brief Met à jour la modulation de fréquence par mouvements souris
 * @param mouse_x Déplacement souris X (-127 à +127)
 * @param mouse_y Déplacement souris Y (-127 à +127)
 */
void dac_cv_update_fm_modulation(int8_t mouse_x, int8_t mouse_y);

/**
 * @brief Contrôle le signal GATE
 * @param state État du GATE (true = HIGH, false = LOW)
 */
void dac_cv_set_gate(bool state);

/**
 * @brief Remet les valeurs CV au centre (reset)
 */
void dac_cv_reset_values(void);

/**
 * @brief Traite toutes les modulations en cours (à appeler régulièrement)
 * Cette fonction gère le portamento, vibrato et modulation FM
 */
void dac_cv_process_modulations(void);

/**
 * @brief Obtient la valeur CV1 actuelle
 * @return Valeur DAC actuelle pour CV1 (0-4095)
 */
uint16_t dac_cv_get_cv1_value(void);

/**
 * @brief Obtient la valeur CV2 actuelle  
 * @return Valeur DAC actuelle pour CV2 (0-4095)
 */
uint16_t dac_cv_get_cv2_value(void);

/**
 * @brief Configure les paramètres du vibrato
 * @param enabled Active/désactive le vibrato
 * @param frequency Fréquence en Hz (0.1 - 20.0)
 * @param depth Profondeur en unités DAC (0 - 200)
 */
void dac_cv_configure_vibrato(bool enabled, float frequency, uint16_t depth);

/**
 * @brief Configure la vitesse du portamento
 * @param speed Vitesse du portamento (0.01 - 0.1, défaut: 0.05)
 */
void dac_cv_configure_portamento_speed(float speed);

/**
 * @brief Obtient l'état actuel du système DAC/CV
 * @param cv1_value Pointeur pour recevoir la valeur CV1 actuelle
 * @param cv2_value Pointeur pour recevoir la valeur CV2 actuelle
 * @param gate_state Pointeur pour recevoir l'état du GATE
 */
void dac_cv_get_state(uint16_t* cv1_value, uint16_t* cv2_value, bool* gate_state);

// Variables partagées (accessibles depuis d'autres modules)
extern uint16_t current_cv1_value; // Valeur actuelle CV1
extern uint16_t current_cv2_value; // Valeur actuelle CV2

#endif // ARDUINO_ARCH_STM32

#endif // DAC_CV_MANAGER_H
