/**
 * @file cv_modulation.h
 * @brief Modulation avancée des signaux CV avec génération sinusoïdale
 * @part of Apple-ADB-Ressurector
 * 
 * @date 2025
 * @author Clément SAILLANT
 * @license GNU GPL v3
 */

#ifndef CV_MODULATION_H
#define CV_MODULATION_H

#include <stdint.h>
#include <stdbool.h>

#ifdef ARDUINO_ARCH_STM32

// Constantes DAC/CV (dupliquées depuis dac_cv_manager.h pour éviter dépendance circulaire)
#ifndef DAC_CV1_CHANNEL
#define DAC_CV1_CHANNEL DAC_CHANNEL_1          // PA4 - DAC1_OUT1
#define DAC_CV2_CHANNEL DAC_CHANNEL_2          // PA5 - DAC1_OUT2
#define CV_CENTER_VALUE 2047                   // Valeur centrale du DAC (1.65V)
#define CV_MAX_VALUE 4095                      // Valeur maximale du DAC
#define CV_MIN_VALUE 0                         // Valeur minimale du DAC
#endif

// Configuration des modulateurs
#define PORTAMENTO_ENABLED      1
#define VIBRATO_ENABLED         1
#define FM_MODULATION_ENABLED   1

// Paramètres de modulation
#define PORTAMENTO_SPEED        0.05f     // Vitesse du portamento (0.01-0.1)
#define VIBRATO_FREQUENCY       800.0f    // Fréquence vibrato en Hz (gamme audio)
#define VIBRATO_DEPTH           50        // Profondeur vibrato (unités DAC)
#define FM_SENSITIVITY          0.1f      // Sensibilité modulation souris

// Structure pour l'état des modulateurs
typedef struct {
    // Portamento
    uint16_t current_cv1;
    uint16_t target_cv1; 
    uint16_t current_cv2;
    uint16_t target_cv2;
    float portamento_phase_cv1;
    float portamento_phase_cv2;
    bool portamento_active_cv1;
    bool portamento_active_cv2;
    
    // Vibrato LFO
    float vibrato_phase_cv1;
    float vibrato_phase_cv2;
    
    // Modulation de fréquence
    float fm_depth_cv1;
    float fm_depth_cv2;
    
} cv_modulation_state_t;

/**
 * @brief Initialise le système de modulation CV
 */
void cv_modulation_init(void);

// Déclaration forward de la fonction DAC (implémentée dans dac_cv_manager)
void dac_cv_write_direct(uint32_t channel, uint16_t value);

/**
 * @brief Démarre une transition portamento vers une nouvelle note
 * @param cv_channel Canal CV (1 ou 2)
 * @param target_cv Valeur CV cible
 */
void cv_modulation_start_portamento(uint8_t cv_channel, uint16_t target_cv);

/**
 * @brief Met à jour la modulation de fréquence à partir des mouvements souris
 * @param mouse_x Déplacement souris X (-127 à +127)  
 * @param mouse_y Déplacement souris Y (-127 à +127)
 */
void cv_modulation_update_fm(int8_t mouse_x, int8_t mouse_y);

/**
 * @brief Traite toutes les modulations et met à jour les DACs
 * Cette fonction doit être appelée régulièrement (ex: 1kHz)
 */
void cv_modulation_process(void);

/**
 * @brief Active/désactive le vibrato
 * @param enabled True pour activer, false pour désactiver
 */
void cv_modulation_set_vibrato(bool enabled);

/**
 * @brief Définit les paramètres du vibrato
 * @param frequency Fréquence en Hz (0.1 - 20.0)
 * @param depth Profondeur en unités DAC (0 - 200)
 */
void cv_modulation_set_vibrato_params(float frequency, uint16_t depth);

/**
 * @brief Obtient l'état actuel des modulateurs
 * @return Pointeur vers la structure d'état (lecture seule)
 */
const cv_modulation_state_t* cv_modulation_get_state(void);

/**
 * @brief Configure les paramètres du vibrato
 * @param enabled Active/désactive le vibrato
 * @param frequency Fréquence en Hz (0.1 - 20.0)
 * @param depth Profondeur en unités DAC (0 - 200)
 */
void cv_modulation_configure_vibrato(bool enabled, float frequency, uint16_t depth);

/**
 * @brief Configure la vitesse du portamento
 * @param speed Vitesse du portamento (0.01 - 0.1, défaut: 0.05)
 */
void cv_modulation_configure_portamento_speed(float speed);

/**
 * @brief Recentre les valeurs CV à leur position neutre (1.65V)
 */
void cv_modulation_reset_cv_values(void);

// Fonctions de debug pour la modulation FM
/**
 * @brief Active/désactive le debug détaillé de la modulation FM avec traitement optimisé
 * @param enabled État du debug (true = activé, false = désactivé)
 */
void cv_modulation_set_fm_debug(bool enabled);

/**
 * @brief Affiche les statistiques de performance du debug optimisé
 */
void cv_modulation_debug_performance_stats(void);

/**
 * @brief Affiche un rapport complet sur l'état de la modulation FM
 */
void cv_modulation_debug_fm_report(void);

/**
 * @brief Teste la modulation FM avec des valeurs prédéfinies
 * @param test_duration Durée du test en millisecondes
 */
void cv_modulation_test_fm(uint32_t test_duration);

#endif // ARDUINO_ARCH_STM32

#endif // CV_MODULATION_H
