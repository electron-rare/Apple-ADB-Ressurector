/**
 * @file dac_cv_manager.cpp
 * @brief Gestionnaire centralisé des sorties DAC, CV et GATE pour STM32F3
 * @part of Apple-ADB-Ressurector
 * 
 * @date 2025
 * @author Clément SAILLANT
 * @license GNU GPL v3
 */

#include "dac_cv_manager.h"

#ifdef ARDUINO_ARCH_STM32
#include <Arduino.h>
#include "stm32f3xx_hal.h"
#include "stm32f3xx_hal_dac.h"
#include "cv_modulation.h"

// Variables globales pour le DAC
static DAC_HandleTypeDef hdac1;
static DAC_ChannelConfTypeDef sConfig;
static bool gate_state = false;

// Variables pour les valeurs CV cumulatives (partagées avec les autres modules)
uint16_t current_cv1_value = CV_CENTER_VALUE;
uint16_t current_cv2_value = CV_CENTER_VALUE;

/**
 * @brief Initialise le DAC STM32F3 (fonction interne)
 */
static bool dac_hardware_init(void) {
    // Configuration du DAC1
    hdac1.Instance = DAC1;
    if (HAL_DAC_Init(&hdac1) != HAL_OK) {
        Serial.println("ERREUR: Initialisation du DAC échouée");
        return false;
    }

    // Configuration du canal 1 (PA4)
    sConfig.DAC_Trigger = DAC_TRIGGER_NONE;
    sConfig.DAC_OutputBuffer = DAC_OUTPUTBUFFER_ENABLE;
    if (HAL_DAC_ConfigChannel(&hdac1, &sConfig, DAC_CV1_CHANNEL) != HAL_OK) {
        Serial.println("ERREUR: Configuration DAC canal 1 échouée");
        return false;
    }

    // Configuration du canal 2 (PA5)
    if (HAL_DAC_ConfigChannel(&hdac1, &sConfig, DAC_CV2_CHANNEL) != HAL_OK) {
        Serial.println("ERREUR: Configuration DAC canal 2 échouée");
        return false;
    }

    // Démarrage des canaux DAC
    if (HAL_DAC_Start(&hdac1, DAC_CV1_CHANNEL) != HAL_OK ||
        HAL_DAC_Start(&hdac1, DAC_CV2_CHANNEL) != HAL_OK) {
        Serial.println("ERREUR: Démarrage des canaux DAC échoué");
        return false;
    }

    return true;
}

/**
 * @brief Initialise le système DAC complet (DAC + CV + GATE + Modulation)
 */
void dac_cv_manager_init(void) {
    Serial.println("Initialisation du gestionnaire DAC/CV...");
    
    // Initialisation du matériel DAC
    if (!dac_hardware_init()) {
        Serial.println("ERREUR: Échec de l'initialisation du DAC");
        return;
    }

    // Initialisation des valeurs CV au centre
    current_cv1_value = CV_CENTER_VALUE;
    current_cv2_value = CV_CENTER_VALUE;
    HAL_DAC_SetValue(&hdac1, DAC_CV1_CHANNEL, DAC_ALIGN_12B_R, current_cv1_value);
    HAL_DAC_SetValue(&hdac1, DAC_CV2_CHANNEL, DAC_ALIGN_12B_R, current_cv2_value);

    // Configuration de la pin GATE comme sortie numérique
    pinMode(GATE_PIN, OUTPUT);
    digitalWrite(GATE_PIN, LOW);
    gate_state = false;

    // Initialisation du système de modulation avancée
    cv_modulation_init();

    Serial.println("Gestionnaire DAC/CV/GATE + Modulation initialisés");
    Serial.println("CV1 (PA4), CV2 (PA5), GATE (PA0) configurés");
}

/**
 * @brief Ferme et désactive le système DAC
 */
void dac_cv_manager_deinit(void) {
    Serial.println("Arrêt du gestionnaire DAC/CV...");
    
    // Arrêt des canaux DAC
    HAL_DAC_Stop(&hdac1, DAC_CV1_CHANNEL);
    HAL_DAC_Stop(&hdac1, DAC_CV2_CHANNEL);
    
    // Désactivation du DAC
    HAL_DAC_DeInit(&hdac1);
    
    // Reset de la pin GATE
    digitalWrite(GATE_PIN, LOW);
    gate_state = false;
    
    Serial.println("Gestionnaire DAC/CV arrêté");
}

/**
 * @brief Écrit directement une valeur sur un canal DAC
 * @param channel Canal DAC (DAC_CHANNEL_1 ou DAC_CHANNEL_2)
 * @param value Valeur 12-bit (0-4095)
 */
void dac_cv_write_direct(uint32_t channel, uint16_t value) {
    // Limitation de sécurité de la valeur
    if (value > CV_MAX_VALUE) value = CV_MAX_VALUE;
    
    HAL_DAC_SetValue(&hdac1, channel, DAC_ALIGN_12B_R, value);
    
    // Mise à jour des variables globales pour le suivi
    if (channel == DAC_CV1_CHANNEL) {
        current_cv1_value = value;
    } else if (channel == DAC_CV2_CHANNEL) {
        current_cv2_value = value;
    }
}

/**
 * @brief Met à jour les valeurs CV avec accumulation (pour la souris)
 * @param offset_x Déplacement horizontal (-127 à +127)
 * @param offset_y Déplacement vertical (-127 à +127)
 */
void dac_cv_update_cumulative(int8_t offset_x, int8_t offset_y) {
    // Calcul des nouvelles valeurs avec accumulation
    int16_t new_cv1 = current_cv1_value + (offset_x * CV_STEP_SIZE);
    int16_t new_cv2 = current_cv2_value + (offset_y * CV_STEP_SIZE);
    
    // Limitation des valeurs dans la plage DAC valide
    if (new_cv1 > CV_MAX_VALUE) new_cv1 = CV_MAX_VALUE;
    if (new_cv1 < CV_MIN_VALUE) new_cv1 = CV_MIN_VALUE;
    if (new_cv2 > CV_MAX_VALUE) new_cv2 = CV_MAX_VALUE;
    if (new_cv2 < CV_MIN_VALUE) new_cv2 = CV_MIN_VALUE;
    
    // Mise à jour des valeurs actuelles
    current_cv1_value = (uint16_t)new_cv1;
    current_cv2_value = (uint16_t)new_cv2;
    
    // Écriture sur les DAC
    HAL_DAC_SetValue(&hdac1, DAC_CV1_CHANNEL, DAC_ALIGN_12B_R, current_cv1_value);
    HAL_DAC_SetValue(&hdac1, DAC_CV2_CHANNEL, DAC_ALIGN_12B_R, current_cv2_value);
    
    // Debug des valeurs mises à jour
    Serial.print("DAC CV mise à jour cumulative - CV1: ");
    Serial.print(current_cv1_value);
    Serial.print(" (");
    Serial.print((float)(current_cv1_value * 3.3 / 4095.0), 2);
    Serial.print("V), CV2: ");
    Serial.print(current_cv2_value);
    Serial.print(" (");
    Serial.print((float)(current_cv2_value * 3.3 / 4095.0), 2);
    Serial.println("V)");
}

/**
 * @brief Démarre une transition portamento vers une valeur CV cible
 * @param cv_channel Canal CV (1 ou 2)
 * @param target_cv Valeur CV cible (0-4095)
 */
void dac_cv_start_portamento(uint8_t cv_channel, uint16_t target_cv) {
    // Limitation de sécurité
    if (target_cv > CV_MAX_VALUE) target_cv = CV_MAX_VALUE;
    
    // Délégation au système de modulation
    cv_modulation_start_portamento(cv_channel, target_cv);
    
    Serial.print("Portamento démarré sur CV");
    Serial.print(cv_channel);
    Serial.print(" vers ");
    Serial.print(target_cv);
    Serial.print(" (");
    Serial.print((float)(target_cv * 3.3 / 4095.0), 2);
    Serial.println("V)");
}

/**
 * @brief Met à jour la modulation de fréquence par mouvements souris
 * @param mouse_x Déplacement souris X (-127 à +127)
 * @param mouse_y Déplacement souris Y (-127 à +127)
 */
void dac_cv_update_fm_modulation(int8_t mouse_x, int8_t mouse_y) {
    // Délégation au système de modulation
    cv_modulation_update_fm(mouse_x, mouse_y);
}

/**
 * @brief Contrôle le signal GATE
 * @param state État du GATE (true = HIGH, false = LOW)
 */
void dac_cv_set_gate(bool state) {
    gate_state = state;
    digitalWrite(GATE_PIN, state ? HIGH : LOW);
    
    Serial.print("GATE ");
    Serial.println(state ? "ON" : "OFF");
}

/**
 * @brief Remet les valeurs CV au centre (reset)
 */
void dac_cv_reset_values(void) {
    current_cv1_value = CV_CENTER_VALUE;
    current_cv2_value = CV_CENTER_VALUE;
    
    HAL_DAC_SetValue(&hdac1, DAC_CV1_CHANNEL, DAC_ALIGN_12B_R, current_cv1_value);
    HAL_DAC_SetValue(&hdac1, DAC_CV2_CHANNEL, DAC_ALIGN_12B_R, current_cv2_value);
    
    // Reset du GATE
    dac_cv_set_gate(false);
    
    Serial.println("Valeurs DAC/CV remises au centre (1.65V)");
}

/**
 * @brief Traite toutes les modulations en cours (à appeler régulièrement)
 */
void dac_cv_process_modulations(void) {
    // Délégation au système de modulation pour traitement temps réel
    cv_modulation_process();
}

/**
 * @brief Obtient la valeur CV1 actuelle
 * @return Valeur DAC actuelle pour CV1 (0-4095)
 */
uint16_t dac_cv_get_cv1_value(void) {
    return current_cv1_value;
}

/**
 * @brief Obtient la valeur CV2 actuelle
 * @return Valeur DAC actuelle pour CV2 (0-4095)
 */
uint16_t dac_cv_get_cv2_value(void) {
    return current_cv2_value;
}

/**
 * @brief Configure les paramètres du vibrato
 * @param enabled Active/désactive le vibrato
 * @param frequency Fréquence en Hz (0.1 - 20.0)
 * @param depth Profondeur en unités DAC (0 - 200)
 */
void dac_cv_configure_vibrato(bool enabled, float frequency, uint16_t depth) {
    cv_modulation_configure_vibrato(enabled, frequency, depth);
    
    Serial.print("Vibrato configuré - État: ");
    Serial.print(enabled ? "ON" : "OFF");
    Serial.print(", Fréquence: ");
    Serial.print(frequency);
    Serial.print("Hz, Profondeur: ");
    Serial.println(depth);
}

/**
 * @brief Configure la vitesse du portamento
 * @param speed Vitesse du portamento (0.01 - 0.1, défaut: 0.05)
 */
void dac_cv_configure_portamento_speed(float speed) {
    cv_modulation_configure_portamento_speed(speed);
    
    Serial.print("Vitesse portamento configurée: ");
    Serial.println(speed);
}

/**
 * @brief Obtient l'état actuel du système DAC/CV
 * @param cv1_value Pointeur pour recevoir la valeur CV1 actuelle
 * @param cv2_value Pointeur pour recevoir la valeur CV2 actuelle
 * @param gate_state_ptr Pointeur pour recevoir l'état du GATE
 */
void dac_cv_get_state(uint16_t* cv1_value, uint16_t* cv2_value, bool* gate_state_ptr) {
    if (cv1_value) *cv1_value = current_cv1_value;
    if (cv2_value) *cv2_value = current_cv2_value;
    if (gate_state_ptr) *gate_state_ptr = gate_state;
}

#else // ARDUINO_ARCH_STM32

// Implémentations vides pour les autres plateformes
void dac_cv_manager_init(void) {}
void dac_cv_manager_deinit(void) {}
void dac_cv_write_direct(uint32_t channel, uint16_t value) {}
void dac_cv_update_cumulative(int8_t offset_x, int8_t offset_y) {}
void dac_cv_start_portamento(uint8_t cv_channel, uint16_t target_cv) {}
void dac_cv_update_fm_modulation(int8_t mouse_x, int8_t mouse_y) {}
void dac_cv_set_gate(bool state) {}
void dac_cv_reset_values(void) {}
void dac_cv_process_modulations(void) {}
uint16_t dac_cv_get_cv1_value(void) { return 0; }
uint16_t dac_cv_get_cv2_value(void) { return 0; }
void dac_cv_configure_vibrato(bool enabled, float frequency, uint16_t depth) {}
void dac_cv_configure_portamento_speed(float speed) {}
void dac_cv_get_state(uint16_t* cv1_value, uint16_t* cv2_value, bool* gate_state_ptr) {}

// Variables partagées (vides pour les autres plateformes)
uint16_t current_cv1_value = 0;
uint16_t current_cv2_value = 0;

#endif // ARDUINO_ARCH_STM32
