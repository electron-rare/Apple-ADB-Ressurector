/**
 * @file cv_modulation.h
 * @brief Modulation avancée des signaux CV avec génération sinusoïdale - STM32H7A3 Version
 * @part of Apple-ADB-Ressurector-H7A3
 * 
 * @date 2025
 * @author Clément SAILLANT
 * @license GNU GPL v3
 * 
 * Adaptations H7A3:
 * - Support DAC haute résolution (12-bit)
 * - Utilisation des timers avancés TIM1/TIM8
 * - Support cache et optimisations Cortex-M7
 * - Fréquences système élevées (480MHz)
 */

#ifndef CV_MODULATION_H7A3_H
#define CV_MODULATION_H7A3_H

#include <stdint.h>
#include <stdbool.h>

#ifdef STM32H7A3xx

// Constantes DAC/CV adaptées pour H7A3
#ifndef DAC_CV1_CHANNEL
#define DAC_CV1_CHANNEL DAC_CHANNEL_1          // PA4 - DAC1_OUT1 (H7A3: DAC haute résolution)
#define DAC_CV2_CHANNEL DAC_CHANNEL_2          // PA5 - DAC1_OUT2 (H7A3: DAC haute résolution)
#define CV_CENTER_VALUE 2047                   // Valeur centrale du DAC (1.65V)
#define CV_MAX_VALUE 4095                      // Valeur maximale du DAC (H7A3: jusqu'à 16-bit possible)
#define CV_MIN_VALUE 0                         // Valeur minimale du DAC
#endif

// Configuration des modulateurs H7A3 (performance améliorée)
#define PORTAMENTO_ENABLED      1
#define VIBRATO_ENABLED         1
#define FM_MODULATION_ENABLED   1

// Paramètres de modulation optimisés H7A3
#define PORTAMENTO_SPEED        0.05f     // Vitesse du portamento (0.01-0.1)
#define VIBRATO_FREQUENCY       800.0f    // Fréquence vibrato en Hz (gamme audio)
#define VIBRATO_DEPTH           50        // Profondeur vibrato (unités DAC)
#define FM_SENSITIVITY          0.1f      // Sensibilité modulation souris

// Spécificités H7A3
#define H7A3_DAC_HIGH_PRECISION 1         // Support DAC haute précision
#define H7A3_CACHE_ENABLED      1         // Utilisation des caches L1
#define H7A3_ADVANCED_TIMERS    1         // Utilisation TIM1/TIM8 pour performances

// Structure pour l'état des modulateurs (identique mais optimisée H7A3)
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
    
    // Extensions H7A3 spécifiques
    uint32_t h7a3_performance_counter;    // Compteur de performance
    bool h7a3_cache_coherency_active;     // État cohérence cache
    
} cv_modulation_state_t;

/**
 * @brief Initialise le système de modulation CV pour H7A3
 */
void cv_modulation_init(void);

/**
 * @brief Initialise les spécificités H7A3 (caches, timers avancés)
 */
void cv_modulation_h7a3_init_advanced(void);

// Déclaration forward de la fonction DAC (implémentée dans dac_cv_manager_h7a3)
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
 * @brief Traite toutes les modulations et met à jour les DACs (version H7A3 optimisée)
 * Cette fonction doit être appelée régulièrement (ex: 10kHz sur H7A3)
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

// Fonctions de debug pour la modulation FM (améliorées H7A3)
/**
 * @brief Active/désactive le debug détaillé de la modulation FM avec traitement optimisé H7A3
 * @param enabled État du debug (true = activé, false = désactivé)
 */
void cv_modulation_set_fm_debug(bool enabled);

/**
 * @brief Affiche les statistiques de performance du debug optimisé H7A3
 */
void cv_modulation_debug_performance_stats(void);

/**
 * @brief Affiche un rapport complet sur l'état de la modulation FM
 */
void cv_modulation_debug_fm_report(void);

/**
 * @brief Teste la modulation FM avec des valeurs prédéfinies (version H7A3 haute performance)
 * @param test_duration Durée du test en millisecondes
 */
void cv_modulation_test_fm(uint32_t test_duration);

// Fonctions spécifiques H7A3
/**
 * @brief Configure les caches L1 pour optimiser les performances CV
 */
void cv_modulation_h7a3_configure_cache(void);

/**
 * @brief Utilise les timers avancés H7A3 pour la modulation haute fréquence
 */
void cv_modulation_h7a3_advanced_timers_setup(void);

/**
 * @brief Affiche les statistiques de performance H7A3 spécifiques
 */
void cv_modulation_h7a3_performance_report(void);

#endif // STM32H7A3xx

#endif // CV_MODULATION_H7A3_H
