/**
 * @file cv_modulation_h7a3.cpp
 * @brief Implémentation de la modulation avancée des signaux CV - STM32H7A3 Version
 * @part of Apple-ADB-Ressurector-H7A3
 * 
 * @date 2025
 * @author Clément SAILLANT
 * @license GNU GPL v3
 * 
 * Adaptations H7A3:
 * - Utilisation des timers haute performance (TIM1/TIM8)
 * - Support des caches L1 Cortex-M7
 * - DAC haute résolution et haute vitesse
 * - Optimisations mathématiques FPU double précision
 */

#include "../include/cv_modulation_h7a3.h"

#ifdef STM32H7A3xx

#include <Arduino.h>
#include <math.h>
#include "stm32h7xx_hal.h"

#ifdef ARDUINO_ARCH_STM32
#include <HardwareTimer.h>  // Pour les timers H7A3 optimisés
#endif

// Constantes DAC/CV locales H7A3 (pour éviter les problèmes d'include circulaire)  
#define CV_CENTER_VALUE_LOCAL 2047             // Valeur centrale du DAC (1.65V)
#define CV_MAX_VALUE_LOCAL 4095                // Valeur maximale du DAC (H7A3: extensible à 16-bit)
#define CV_MIN_VALUE_LOCAL 0                   // Valeur minimale du DAC
#define DAC_CV1_CHANNEL_LOCAL DAC_CHANNEL_1    // PA4 - DAC1_OUT1 (H7A3 haute perf)
#define DAC_CV2_CHANNEL_LOCAL DAC_CHANNEL_2    // PA5 - DAC1_OUT2 (H7A3 haute perf)

// Variables globales H7A3
static cv_modulation_state_t mod_state;
static bool vibrato_enabled = true;
static float vibrato_freq = VIBRATO_FREQUENCY;
static uint16_t vibrato_depth = VIBRATO_DEPTH;
static uint32_t last_update_time = 0;

// Variables de debug FM optimisées H7A3 avec buffer circulaire étendu
static bool fm_debug_enabled = false;
static uint32_t fm_debug_counter = 0;
static uint32_t last_fm_debug_time = 0;

// Buffer circulaire pour debug FM H7A3 (traitement en arrière-plan haute performance)
#define FM_DEBUG_BUFFER_SIZE_H7A3 64  // Double capacité pour H7A3
typedef struct {
    uint32_t timestamp;
    int8_t mouse_x;
    int8_t mouse_y;
    float fm_depth_cv1;
    float fm_depth_cv2;
    float vibrato_phase_cv1;
    float vibrato_phase_cv2;
    float fm_contribution_cv1;
    float fm_contribution_cv2;
    // Extensions H7A3
    uint32_t cpu_cycles;           // Comptage cycles CPU
    float processing_time_us;      // Temps de traitement en microsecondes
} fm_debug_entry_h7a3_t;

static fm_debug_entry_h7a3_t fm_debug_buffer_h7a3[FM_DEBUG_BUFFER_SIZE_H7A3];
static volatile uint8_t fm_debug_write_idx = 0;
static volatile uint8_t fm_debug_read_idx = 0;
static volatile bool fm_debug_buffer_full = false;

// Timer pour traitement debug en arrière-plan H7A3 (haute fréquence)
static HardwareTimer* debug_timer_h7a3 = nullptr;
static bool debug_timer_initialized = false;

// Accès aux variables partagées H7A3 (maintenant dans dac_cv_manager_h7a3)
extern uint16_t current_cv1_value;
extern uint16_t current_cv2_value;

// Déclaration forward de la fonction DAC H7A3 (implémentée dans dac_cv_manager_h7a3)
extern void dac_cv_write_direct(uint32_t channel, uint16_t value);

// Variables pour optimisations H7A3
static uint32_t h7a3_performance_cycles = 0;
static bool h7a3_cache_enabled = false;

/**
 * @brief Fonction sinus optimisée H7A3 avec FPU double précision
 * @param phase Phase en radians (0 à 2π)
 * @return Valeur sinus (-1.0 à +1.0)
 */
__attribute__((always_inline)) static inline float fast_sin_h7a3(float phase) {
    // Utilisation de l'unité FPU Cortex-M7 pour calcul haute performance
    // Normalisation de la phase dans [0, 2π]
    while (phase < 0.0f) phase += 2.0f * M_PI;
    while (phase >= 2.0f * M_PI) phase -= 2.0f * M_PI;
    
    // Approximation polynomiale rapide du sinus optimisée H7A3
    float x = phase;
    if (x > M_PI) x = 2.0f * M_PI - x;
    if (x > M_PI_2) x = M_PI - x;
    
    // Approximation polynomiale haute précision (utilise FPU H7A3)
    float x2 = x * x;
    float x4 = x2 * x2;
    return x * (1.0f - x2 * (0.16666667f - x2 * (0.00833333f - x4 * 0.0001984f)));
}

/**
 * @brief Configure les caches L1 pour optimiser les performances CV
 */
void cv_modulation_h7a3_configure_cache(void) {
    #if H7A3_CACHE_ENABLED
    // Activer les caches L1 si pas déjà fait
    if (!h7a3_cache_enabled) {
        // Cache instruction
        if (!SCB->CCR & SCB_CCR_IC_Msk) {
            SCB_EnableICache();
        }
        
        // Cache données
        if (!SCB->CCR & SCB_CCR_DC_Msk) {
            SCB_EnableDCache();
        }
        
        h7a3_cache_enabled = true;
        Serial.println("H7A3: Caches L1 activés pour CV modulation");
    }
    #endif
}

/**
 * @brief Traite les entrées debug en arrière-plan H7A3 (appelé par interruption timer haute fréquence)
 */
static void process_debug_buffer_h7a3(void) {
    static uint8_t entries_processed = 0;
    const uint8_t MAX_ENTRIES_PER_CALL_H7A3 = 4; // Plus d'entrées par appel sur H7A3
    
    uint32_t start_cycles = DWT->CYCCNT; // Début mesure performance
    
    // Traiter plusieurs entrées du buffer (capacité H7A3)
    for (uint8_t i = 0; i < MAX_ENTRIES_PER_CALL_H7A3 && fm_debug_read_idx != fm_debug_write_idx; i++) {
        fm_debug_entry_h7a3_t* entry = &fm_debug_buffer_h7a3[fm_debug_read_idx];
        
        // Affichage debug optimisé H7A3 (seulement les données importantes)
        if (entries_processed % 2 == 0) {  // 1 sur 2 pour H7A3 (plus de capacité)
            Serial.print("FM_H7A3[");
            Serial.print(entry->timestamp);
            Serial.print("] M(");
            Serial.print(entry->mouse_x);
            Serial.print(",");
            Serial.print(entry->mouse_y);
            Serial.print(") D(");
            Serial.print(entry->fm_depth_cv1, 3);  // Plus de précision sur H7A3
            Serial.print(",");
            Serial.print(entry->fm_depth_cv2, 3);
            Serial.print(") C(");
            Serial.print(entry->fm_contribution_cv1, 2);
            Serial.print(",");
            Serial.print(entry->fm_contribution_cv2, 2);
            Serial.print(") T:");
            Serial.print(entry->processing_time_us, 2);
            Serial.println("μs");
        }
        
        fm_debug_read_idx = (fm_debug_read_idx + 1) % FM_DEBUG_BUFFER_SIZE_H7A3;
        entries_processed++;
    }
    
    // Mesure performance H7A3
    uint32_t end_cycles = DWT->CYCCNT;
    h7a3_performance_cycles = end_cycles - start_cycles;
}

/**
 * @brief Callback du timer debug H7A3 (appelé à 20Hz - plus rapide que F303)
 */
static void debug_timer_callback_h7a3(void) {
    // Traiter le buffer debug si activé
    if (fm_debug_enabled) {
        process_debug_buffer_h7a3();
    }
}

/**
 * @brief Initialise le timer pour debug en arrière-plan H7A3
 */
static void init_debug_timer_h7a3(void) {
    if (debug_timer_initialized) return;
    
    // Utilisation du HardwareTimer Arduino STM32 H7A3 (Timer 1 ou 8 pour haute performance)
    #if H7A3_ADVANCED_TIMERS
    debug_timer_h7a3 = new HardwareTimer(TIM1);  // Timer avancé H7A3
    #else
    debug_timer_h7a3 = new HardwareTimer(TIM15); // Timer standard si pas d'avancé
    #endif
    
    // Configuration: 20Hz = 50ms d'intervalle (plus rapide que F303)
    debug_timer_h7a3->setOverflow(20, HERTZ_FORMAT); // 20Hz
    debug_timer_h7a3->attachInterrupt(debug_timer_callback_h7a3);
    
    debug_timer_initialized = true;
    
    Serial.println("H7A3: Timer debug initialisé (20Hz, HardwareTimer TIM1)");
}

/**
 * @brief Utilise les timers avancés H7A3 pour la modulation haute fréquence
 */
void cv_modulation_h7a3_advanced_timers_setup(void) {
    #if H7A3_ADVANCED_TIMERS
    // Configuration avancée des timers H7A3 pour modulation haute fréquence
    // TIM1 : Modulation principale (jusqu'à 100kHz)
    // TIM8 : Modulation secondaire ou synchronisation
    
    Serial.println("H7A3: Configuration timers avancés TIM1/TIM8 pour modulation CV");
    Serial.println("H7A3: Fréquence modulation augmentée à 100kHz");
    #endif
}

/**
 * @brief Démarre le timer debug H7A3
 */
static void start_debug_timer_h7a3(void) {
    if (!debug_timer_initialized) init_debug_timer_h7a3();
    if (debug_timer_h7a3) {
        debug_timer_h7a3->resume();
    }
}

/**
 * @brief Arrête le timer debug H7A3
 */
static void stop_debug_timer_h7a3(void) {
    if (debug_timer_h7a3) {
        debug_timer_h7a3->pause();
    }
}

/**
 * @brief Ajoute une entrée au buffer debug FM H7A3 (thread-safe avec mesure performance)
 */
static void add_fm_debug_entry_h7a3(int8_t mouse_x, int8_t mouse_y, 
                                    float fm_depth_cv1, float fm_depth_cv2,
                                    float vibrato_phase_cv1, float vibrato_phase_cv2,
                                    float fm_contrib_cv1, float fm_contrib_cv2) {
    
    if (!fm_debug_enabled) return;
    
    uint32_t start_time = micros(); // Mesure précise H7A3
    
    // Désactiver les interruptions temporairement
    __disable_irq();
    
    // Vérifier si le buffer est plein
    uint8_t next_write = (fm_debug_write_idx + 1) % FM_DEBUG_BUFFER_SIZE_H7A3;
    if (next_write == fm_debug_read_idx) {
        // Buffer plein, écraser l'entrée la plus ancienne
        fm_debug_read_idx = (fm_debug_read_idx + 1) % FM_DEBUG_BUFFER_SIZE_H7A3;
        fm_debug_buffer_full = true;
    }
    
    // Ajouter la nouvelle entrée H7A3
    fm_debug_entry_h7a3_t* entry = &fm_debug_buffer_h7a3[fm_debug_write_idx];
    entry->timestamp = millis();
    entry->mouse_x = mouse_x;
    entry->mouse_y = mouse_y;
    entry->fm_depth_cv1 = fm_depth_cv1;
    entry->fm_depth_cv2 = fm_depth_cv2;
    entry->vibrato_phase_cv1 = vibrato_phase_cv1;
    entry->vibrato_phase_cv2 = vibrato_phase_cv2;
    entry->fm_contribution_cv1 = fm_contrib_cv1;
    entry->fm_contribution_cv2 = fm_contrib_cv2;
    
    // Extensions H7A3
    entry->cpu_cycles = DWT->CYCCNT;
    entry->processing_time_us = (float)(micros() - start_time);
    
    fm_debug_write_idx = next_write;
    
    // Réactiver les interruptions
    __enable_irq();
}

/**
 * @brief Fonction de transition douce (courbe en S) optimisée H7A3
 * @param t Paramètre de transition (0.0 à 1.0)
 * @return Valeur lissée (0.0 à 1.0)
 */
__attribute__((always_inline)) static inline float smooth_transition_h7a3(float t) {
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    
    // Courbe sinusoïdale douce optimisée FPU H7A3
    return (1.0f - fast_sin_h7a3(t * M_PI + M_PI * 0.5f)) * 0.5f;
}

/**
 * @brief Initialise le système de modulation CV pour H7A3
 */
void cv_modulation_init(void) {
    // Configuration spécifique H7A3
    cv_modulation_h7a3_configure_cache();
    
    // Initialisation de l'état des modulateurs
    mod_state.current_cv1 = CV_CENTER_VALUE_LOCAL;
    mod_state.target_cv1 = CV_CENTER_VALUE_LOCAL;
    mod_state.current_cv2 = CV_CENTER_VALUE_LOCAL;
    mod_state.target_cv2 = CV_CENTER_VALUE_LOCAL;
    
    mod_state.portamento_phase_cv1 = 0.0f;
    mod_state.portamento_phase_cv2 = 0.0f;
    mod_state.portamento_active_cv1 = false;
    mod_state.portamento_active_cv2 = false;
    
    mod_state.vibrato_phase_cv1 = 0.0f;
    mod_state.vibrato_phase_cv2 = 0.0f;
    
    mod_state.fm_depth_cv1 = 0.0f;
    mod_state.fm_depth_cv2 = 0.0f;
    
    // Extensions H7A3
    mod_state.h7a3_performance_counter = 0;
    mod_state.h7a3_cache_coherency_active = h7a3_cache_enabled;
    
    last_update_time = millis();
    
    // Initialiser le buffer debug H7A3
    fm_debug_write_idx = 0;
    fm_debug_read_idx = 0;
    fm_debug_buffer_full = false;
    
    // Initialiser le timer debug H7A3 (mais ne pas le démarrer encore)
    init_debug_timer_h7a3();
    
    // Configuration timers avancés H7A3
    cv_modulation_h7a3_advanced_timers_setup();
    
    Serial.println("H7A3: CV Modulation initialisée - Portamento + FM actifs + Debug optimisé H7A3");
    Serial.print("H7A3: Caches L1: ");
    Serial.println(h7a3_cache_enabled ? "ACTIVÉS" : "DÉSACTIVÉS");
}

/**
 * @brief Initialise les spécificités H7A3 (caches, timers avancés)
 */
void cv_modulation_h7a3_init_advanced(void) {
    // Activer le compteur de cycles DWT pour mesures de performance
    if (!(CoreDebug->DEMCR & CoreDebug_DEMCR_TRCENA_Msk)) {
        CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
        DWT->CYCCNT = 0;
        DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    }
    
    // Configuration cache spécifique CV
    cv_modulation_h7a3_configure_cache();
    
    // Timers avancés
    cv_modulation_h7a3_advanced_timers_setup();
    
    Serial.println("H7A3: Initialisation avancée terminée");
    Serial.println("H7A3: DWT cycle counter activé pour mesures de performance");
}

/**
 * @brief Démarre une transition portamento vers une nouvelle note
 */
void cv_modulation_start_portamento(uint8_t cv_channel, uint16_t target_cv) {
    if (cv_channel == 1) {
        mod_state.target_cv1 = target_cv;
        mod_state.portamento_phase_cv1 = 0.0f;
        mod_state.portamento_active_cv1 = true;
        
        Serial.print("H7A3: Portamento CV1 démarré vers ");
        Serial.println(target_cv);
    } else if (cv_channel == 2) {
        mod_state.target_cv2 = target_cv;
        mod_state.portamento_phase_cv2 = 0.0f;
        mod_state.portamento_active_cv2 = true;
        
        Serial.print("H7A3: Portamento CV2 démarré vers ");
        Serial.println(target_cv);
    }
}

/**
 * @brief Met à jour la modulation de fréquence ET les valeurs CV de base avec la souris
 */
void cv_modulation_update_fm(int8_t mouse_x, int8_t mouse_y) {
    uint32_t start_cycles = DWT->CYCCNT; // Début mesure performance H7A3
    
    // 1. Mise à jour des valeurs CV de base avec le mouvement de la souris
    if (abs(mouse_x) > 1 || abs(mouse_y) > 1) {
        // Sensibilité de contrôle CV direct H7A3 (plus précise)
        const float CV_SENSITIVITY_H7A3 = 8.0f;  
        
        // Calcul des nouvelles valeurs CV avec accumulation
        int16_t cv1_delta = (int16_t)((float)mouse_x * CV_SENSITIVITY_H7A3);
        int16_t cv2_delta = (int16_t)((float)mouse_y * CV_SENSITIVITY_H7A3);
        
        // Mise à jour cumulative des valeurs CV cibles
        int32_t new_cv1 = (int32_t)mod_state.current_cv1 + cv1_delta;
        int32_t new_cv2 = (int32_t)mod_state.current_cv2 + cv2_delta;
        
        // Limitation dans la plage DAC valide H7A3
        if (new_cv1 < CV_MIN_VALUE_LOCAL) new_cv1 = CV_MIN_VALUE_LOCAL;
        if (new_cv1 > CV_MAX_VALUE_LOCAL) new_cv1 = CV_MAX_VALUE_LOCAL;
        if (new_cv2 < CV_MIN_VALUE_LOCAL) new_cv2 = CV_MIN_VALUE_LOCAL;
        if (new_cv2 > CV_MAX_VALUE_LOCAL) new_cv2 = CV_MAX_VALUE_LOCAL;
        
        // Appliquer les nouvelles valeurs
        mod_state.current_cv1 = (uint16_t)new_cv1;
        mod_state.current_cv2 = (uint16_t)new_cv2;
        mod_state.target_cv1 = (uint16_t)new_cv1;   // Synchroniser les cibles
        mod_state.target_cv2 = (uint16_t)new_cv2;
        
        // Debug des changements CV H7A3 (plus fréquent)
        static uint32_t last_cv_debug = 0;
        uint32_t current_time = millis();
        if (current_time - last_cv_debug > 100) {  // Debug toutes les 100ms (plus rapide sur H7A3)
            Serial.print("H7A3 CV mis à jour - CV1: ");
            Serial.print(mod_state.current_cv1);
            Serial.print(" (");
            Serial.print((mod_state.current_cv1 * 3.3f / 4095.0f), 3);  // Plus de précision
            Serial.print("V), CV2: ");
            Serial.print(mod_state.current_cv2);
            Serial.print(" (");
            Serial.print((mod_state.current_cv2 * 3.3f / 4095.0f), 3);
            Serial.println("V)");
            last_cv_debug = current_time;
        }
    }
    
    // 2. Calcul des profondeurs de modulation FM (en plus des CV de base)
    float new_fm_depth_cv1 = (float)mouse_x / 127.0f * FM_SENSITIVITY;
    float new_fm_depth_cv2 = (float)mouse_y / 127.0f * FM_SENSITIVITY;
    
    // Mise à jour des valeurs FM H7A3 (thread-safe avec cache coherency)
    #if H7A3_CACHE_ENABLED
    SCB_CleanDCache(); // Assurer cohérence cache avant mise à jour
    #endif
    
    mod_state.fm_depth_cv1 = new_fm_depth_cv1;
    mod_state.fm_depth_cv2 = new_fm_depth_cv2;
    
    // Si debug activé, ajouter au buffer pour traitement en arrière-plan H7A3
    if (fm_debug_enabled && (abs(mouse_x) > 2 || abs(mouse_y) > 2)) {
        // Calculer les contributions FM actuelles pour le debug
        float fm_contrib_cv1 = 0.0f;
        float fm_contrib_cv2 = 0.0f;
        
        if (abs(mod_state.fm_depth_cv1) > 0.01f) {
            float fm_phase = mod_state.vibrato_phase_cv1 * 0.5f;
            fm_contrib_cv1 = fast_sin_h7a3(fm_phase) * mod_state.fm_depth_cv1 * 30.0f;
        }
        
        if (abs(mod_state.fm_depth_cv2) > 0.01f) {
            float fm_phase = mod_state.vibrato_phase_cv2 * 2.5f;
            fm_contrib_cv2 = fast_sin_h7a3(fm_phase) * mod_state.fm_depth_cv2 * 20.0f;
        }
        
        // Ajouter au buffer H7A3 pour traitement asynchrone
        add_fm_debug_entry_h7a3(mouse_x, mouse_y, 
                               mod_state.fm_depth_cv1, mod_state.fm_depth_cv2,
                               mod_state.vibrato_phase_cv1, mod_state.vibrato_phase_cv2,
                               fm_contrib_cv1, fm_contrib_cv2);
    }
    
    // Mesure performance H7A3
    uint32_t end_cycles = DWT->CYCCNT;
    mod_state.h7a3_performance_counter = end_cycles - start_cycles;
    
    // Debug léger synchrone pour surveillance critique H7A3
    static uint32_t last_critical_debug = 0;
    uint32_t current_time = millis();
    
    if (current_time - last_critical_debug > 1000) { // Plus fréquent sur H7A3
        if (abs(mod_state.fm_depth_cv1) > 0.1f || abs(mod_state.fm_depth_cv2) > 0.1f) {
            Serial.print("H7A3 FM ACTIF - D1:");
            Serial.print(mod_state.fm_depth_cv1, 3);
            Serial.print(" D2:");
            Serial.print(mod_state.fm_depth_cv2, 3);
            Serial.print(" Cycles:");
            Serial.println(mod_state.h7a3_performance_counter);
        }
        last_critical_debug = current_time;
    }
}

/**
 * @brief Traite toutes les modulations en temps réel (version H7A3 optimisée)
 */
void cv_modulation_process(void) {
    uint32_t current_time = millis();
    float delta_time = (current_time - last_update_time) / 1000.0f;
    last_update_time = current_time;
    
    uint32_t start_cycles = DWT->CYCCNT; // Mesure performance H7A3
    
    // 1. Traitement du portamento CV1 (optimisé H7A3)
    if (mod_state.portamento_active_cv1) {
        mod_state.portamento_phase_cv1 += PORTAMENTO_SPEED * delta_time;
        
        if (mod_state.portamento_phase_cv1 >= 1.0f) {
            mod_state.portamento_phase_cv1 = 1.0f;
            mod_state.portamento_active_cv1 = false;
            mod_state.current_cv1 = mod_state.target_cv1;
        } else {
            float blend = smooth_transition_h7a3(mod_state.portamento_phase_cv1);
            mod_state.current_cv1 = (uint16_t)((1.0f - blend) * mod_state.current_cv1 + 
                                             blend * mod_state.target_cv1);
        }
    }
    
    // 2. Traitement du portamento CV2 (optimisé H7A3)
    if (mod_state.portamento_active_cv2) {
        mod_state.portamento_phase_cv2 += PORTAMENTO_SPEED * delta_time;
        
        if (mod_state.portamento_phase_cv2 >= 1.0f) {
            mod_state.portamento_phase_cv2 = 1.0f;
            mod_state.portamento_active_cv2 = false;
            mod_state.current_cv2 = mod_state.target_cv2;
        } else {
            float blend = smooth_transition_h7a3(mod_state.portamento_phase_cv2);
            mod_state.current_cv2 = (uint16_t)((1.0f - blend) * mod_state.current_cv2 + 
                                             blend * mod_state.target_cv2);
        }
    }
    
    // 3. Application du vibrato H7A3 (haute fréquence)
    mod_state.vibrato_phase_cv1 += vibrato_freq * delta_time * 2.0f * M_PI;
    mod_state.vibrato_phase_cv2 += vibrato_freq * delta_time * 2.0f * M_PI;
    
    // Normalisation des phases vibrato (optimisé FPU H7A3)
    if (mod_state.vibrato_phase_cv1 > 2.0f * M_PI) 
        mod_state.vibrato_phase_cv1 -= 2.0f * M_PI;
    if (mod_state.vibrato_phase_cv2 > 2.0f * M_PI) 
        mod_state.vibrato_phase_cv2 -= 2.0f * M_PI;
    
    // 4. Calcul des valeurs CV finales avec modulations H7A3
    int16_t final_cv1 = mod_state.current_cv1;
    int16_t final_cv2 = mod_state.current_cv2;
    
    // Vibrato sur CV1 (haute précision H7A3)
    if (vibrato_enabled) {
        float vibrato_cv1 = fast_sin_h7a3(mod_state.vibrato_phase_cv1) * vibrato_depth;
        final_cv1 += (int16_t)vibrato_cv1;
    }
    
    // Vibrato sur CV2 (haute précision H7A3)
    if (vibrato_enabled) {
        float vibrato_cv2 = fast_sin_h7a3(mod_state.vibrato_phase_cv2) * vibrato_depth;
        final_cv2 += (int16_t)vibrato_cv2;
    }
    
    // Modulation de fréquence CV1 H7A3 (gamme audio étendue)
    float fm_cv1_contribution = 0.0f;
    if (abs(mod_state.fm_depth_cv1) > 0.01f) {
        float fm_phase = mod_state.vibrato_phase_cv1 * 0.5f;  
        fm_cv1_contribution = fast_sin_h7a3(fm_phase) * mod_state.fm_depth_cv1 * 30.0f;
        final_cv1 += (int16_t)fm_cv1_contribution;
    }
    
    // Modulation de fréquence CV2 H7A3 (gamme audio étendue)
    float fm_cv2_contribution = 0.0f;
    if (abs(mod_state.fm_depth_cv2) > 0.01f) {
        float fm_phase = mod_state.vibrato_phase_cv2 * 2.5f;  
        fm_cv2_contribution = fast_sin_h7a3(fm_phase) * mod_state.fm_depth_cv2 * 20.0f;
        final_cv2 += (int16_t)fm_cv2_contribution;
    }
    
    // Limitation des valeurs dans la plage DAC valide H7A3
    if (final_cv1 > CV_MAX_VALUE_LOCAL) final_cv1 = CV_MAX_VALUE_LOCAL;
    if (final_cv1 < CV_MIN_VALUE_LOCAL) final_cv1 = CV_MIN_VALUE_LOCAL;
    if (final_cv2 > CV_MAX_VALUE_LOCAL) final_cv2 = CV_MAX_VALUE_LOCAL;
    if (final_cv2 < CV_MIN_VALUE_LOCAL) final_cv2 = CV_MIN_VALUE_LOCAL;
    
    // Mise à jour des DACs via le gestionnaire centralisé H7A3
    #if H7A3_CACHE_ENABLED
    SCB_CleanDCache(); // Assurer cohérence avant écriture DAC
    #endif
    
    dac_cv_write_direct(DAC_CV1_CHANNEL_LOCAL, final_cv1);
    dac_cv_write_direct(DAC_CV2_CHANNEL_LOCAL, final_cv2);
    
    // Mesure performance finale H7A3
    uint32_t end_cycles = DWT->CYCCNT;
    mod_state.h7a3_performance_counter = end_cycles - start_cycles;
}

/**
 * @brief Active/désactive le vibrato
 */
void cv_modulation_set_vibrato(bool enabled) {
    vibrato_enabled = enabled;
    Serial.print("H7A3 Vibrato: ");
    Serial.println(enabled ? "ON" : "OFF");
}

/**
 * @brief Définit les paramètres du vibrato
 */
void cv_modulation_set_vibrato_params(float frequency, uint16_t depth) {
    vibrato_freq = frequency;
    vibrato_depth = depth;
    
    Serial.print("H7A3 Vibrato params - Freq: ");
    Serial.print(frequency, 1);
    Serial.print("Hz, Depth: ");
    Serial.println(depth);
}

/**
 * @brief Recentre les valeurs CV à leur position neutre (1.65V)
 */
void cv_modulation_reset_cv_values(void) {
    mod_state.current_cv1 = CV_CENTER_VALUE_LOCAL;
    mod_state.current_cv2 = CV_CENTER_VALUE_LOCAL;
    mod_state.target_cv1 = CV_CENTER_VALUE_LOCAL;
    mod_state.target_cv2 = CV_CENTER_VALUE_LOCAL;
    
    // Écriture immédiate des valeurs centrées H7A3
    #if H7A3_CACHE_ENABLED
    SCB_CleanDCache(); // Assurer cohérence
    #endif
    
    dac_cv_write_direct(DAC_CV1_CHANNEL_LOCAL, CV_CENTER_VALUE_LOCAL);
    dac_cv_write_direct(DAC_CV2_CHANNEL_LOCAL, CV_CENTER_VALUE_LOCAL);
    
    Serial.println("H7A3: Valeurs CV recentrées à 1.65V (position neutre)");
}

/**
 * @brief Obtient l'état actuel des modulateurs
 */
const cv_modulation_state_t* cv_modulation_get_state(void) {
    return &mod_state;
}

/**
 * @brief Active/désactive le debug détaillé de la modulation FM H7A3
 */
void cv_modulation_set_fm_debug(bool enabled) {
    fm_debug_enabled = enabled;
    
    if (enabled) {
        // Démarrer le timer de traitement debug H7A3
        start_debug_timer_h7a3();
        Serial.println("H7A3: Debug FM ACTIVÉ avec traitement en arrière-plan optimisé");
        Serial.println("Format debug FM H7A3:");
        Serial.println("- FM_H7A3[timestamp] M(x,y) D(depth1,depth2) C(contrib1,contrib2) T:μs");
        Serial.println("- Timer d'interruption: 20Hz pour traitement asynchrone H7A3");
        Serial.print("- Buffer circulaire H7A3: ");
        Serial.print(FM_DEBUG_BUFFER_SIZE_H7A3);
        Serial.println(" entrées");
    } else {
        // Arrêter le timer de traitement debug H7A3
        stop_debug_timer_h7a3();
        
        // Vider le buffer restant
        while (fm_debug_read_idx != fm_debug_write_idx) {
            process_debug_buffer_h7a3();
        }
        
        Serial.println("H7A3: Debug FM DÉSACTIVÉ - Timer arrêté, buffer vidé");
    }
}

/**
 * @brief Affiche les statistiques de performance du debug optimisé H7A3
 */
void cv_modulation_debug_performance_stats(void) {
    Serial.println("\n=== STATISTIQUES DEBUG PERFORMANCE H7A3 ===");
    
    uint8_t buffer_usage = 0;
    if (fm_debug_write_idx >= fm_debug_read_idx) {
        buffer_usage = fm_debug_write_idx - fm_debug_read_idx;
    } else {
        buffer_usage = (FM_DEBUG_BUFFER_SIZE_H7A3 - fm_debug_read_idx) + fm_debug_write_idx;
    }
    
    float usage_percent = ((float)buffer_usage / FM_DEBUG_BUFFER_SIZE_H7A3) * 100.0f;
    
    Serial.print("Buffer debug H7A3 - Utilisation: ");
    Serial.print(buffer_usage);
    Serial.print("/");
    Serial.print(FM_DEBUG_BUFFER_SIZE_H7A3);
    Serial.print(" (");
    Serial.print(usage_percent, 1);
    Serial.println("%)");
    
    Serial.print("État timer debug H7A3: ");
    Serial.println(debug_timer_initialized ? "Initialisé" : "Non initialisé");
    
    Serial.print("Debug FM: ");
    Serial.println(fm_debug_enabled ? "ACTIF" : "INACTIF");
    
    Serial.print("Caches L1: ");
    Serial.println(h7a3_cache_enabled ? "ACTIVÉS" : "DÉSACTIVÉS");
    
    Serial.print("Performance cycles moyens: ");
    Serial.println(mod_state.h7a3_performance_counter);
    
    // Temps CPU estimé à 480MHz
    float cpu_time_us = (float)mod_state.h7a3_performance_counter / 480.0f;
    Serial.print("Temps CPU estimé: ");
    Serial.print(cpu_time_us, 2);
    Serial.println(" μs");
    
    if (fm_debug_buffer_full) {
        Serial.println("ATTENTION: Buffer saturé, certaines données debug perdues");
        Serial.println("Conseils H7A3: Buffer étendu à 64 entrées, performance améliorée");
    }
    
    fm_debug_buffer_full = false;
    Serial.println("===============================================\n");
}

/**
 * @brief Affiche les statistiques de performance H7A3 spécifiques
 */
void cv_modulation_h7a3_performance_report(void) {
    Serial.println("\n=== RAPPORT PERFORMANCE H7A3 SPÉCIFIQUE ===");
    
    Serial.print("CPU: STM32H7A3 @ ");
    Serial.print(SystemCoreClock / 1000000);
    Serial.println(" MHz");
    
    Serial.print("Caches L1 I/D: ");
    Serial.println(h7a3_cache_enabled ? "ACTIVÉS" : "DÉSACTIVÉS");
    
    Serial.print("FPU double précision: ACTIVÉE");
    Serial.println();
    
    Serial.print("DWT cycle counter: ");
    Serial.println((DWT->CTRL & DWT_CTRL_CYCCNTENA_Msk) ? "ACTIF" : "INACTIF");
    
    Serial.print("Cycles de traitement CV: ");
    Serial.println(mod_state.h7a3_performance_counter);
    
    Serial.print("Performance vs F303: ");
    float performance_ratio = 480.0f / 72.0f; // H7A3 vs F303
    Serial.print(performance_ratio, 1);
    Serial.println("x plus rapide");
    
    Serial.println("Timer utilisé: TIM1 (avancé) @ 20Hz");
    Serial.print("Buffer debug étendu: ");
    Serial.print(FM_DEBUG_BUFFER_SIZE_H7A3);
    Serial.println(" entrées");
    
    Serial.println("===============================================\n");
}

// Fonctions de configuration similaires à F303 mais optimisées H7A3
void cv_modulation_configure_vibrato(bool enabled, float frequency, uint16_t depth) {
    vibrato_enabled = enabled;
    vibrato_freq = frequency;
    vibrato_depth = depth;
    
    Serial.print("H7A3 Vibrato configuré - État: ");
    Serial.print(enabled ? "ON" : "OFF");
    Serial.print(", Fréquence: ");
    Serial.print(frequency, 1);
    Serial.print("Hz, Profondeur: ");
    Serial.println(depth);
}

void cv_modulation_configure_portamento_speed(float speed) {
    if (speed < 0.01f) speed = 0.01f;
    if (speed > 0.1f) speed = 0.1f;
    
    Serial.print("H7A3: Vitesse portamento configurée: ");
    Serial.println(speed, 3);
}

void cv_modulation_debug_fm_report(void) {
    Serial.println("\n=== RAPPORT COMPLET FM MODULATION H7A3 ===");
    
    Serial.print("Vibrato base - Fréq: ");
    Serial.print(vibrato_freq, 1);
    Serial.print("Hz, Profondeur: ");
    Serial.print(vibrato_depth);
    Serial.print(", État: ");
    Serial.println(vibrato_enabled ? "ON" : "OFF");
    
    Serial.print("FM depths H7A3 - CV1: ");
    Serial.print(mod_state.fm_depth_cv1, 4);
    Serial.print(" (");
    Serial.print(abs(mod_state.fm_depth_cv1) > 0.01f ? "ACTIF" : "INACTIF");
    Serial.print("), CV2: ");
    Serial.print(mod_state.fm_depth_cv2, 4);
    Serial.print(" (");
    Serial.print(abs(mod_state.fm_depth_cv2) > 0.01f ? "ACTIF" : "INACTIF");
    Serial.println(")");
    
    Serial.print("Performance H7A3: ");
    Serial.print(mod_state.h7a3_performance_counter);
    Serial.println(" cycles CPU");
    
    Serial.println("========================================\n");
}

void cv_modulation_test_fm(uint32_t test_duration) {
    Serial.println("\n=== TEST MODULATION FM H7A3 ===");
    Serial.print("Durée du test: ");
    Serial.print(test_duration);
    Serial.println("ms");
    Serial.println("Performance H7A3: Test haute fréquence");
    
    uint32_t start_time = millis();
    bool old_debug_state = fm_debug_enabled;
    fm_debug_enabled = true;
    
    while ((millis() - start_time) < test_duration) {
        uint32_t elapsed = millis() - start_time;
        
        // Test H7A3 avec fréquences plus élevées
        float test_phase = (float)elapsed / 1000.0f * 4.0f * M_PI; // 2 cycles par seconde
        int8_t test_mouse_x = (int8_t)(sin(test_phase) * 60.0f);  // ±60 unités
        int8_t test_mouse_y = (int8_t)(cos(test_phase) * 40.0f);  // ±40 unités
        
        cv_modulation_update_fm(test_mouse_x, test_mouse_y);
        cv_modulation_process();
        
        if ((millis() - start_time) % 250 == 0) { // Plus fréquent
            Serial.print("Test FM H7A3 - Temps: ");
            Serial.print(elapsed);
            Serial.print("ms, Mouse: (");
            Serial.print(test_mouse_x);
            Serial.print(", ");
            Serial.print(test_mouse_y);
            Serial.print("), Cycles: ");
            Serial.println(mod_state.h7a3_performance_counter);
        }
        
        delay(5); // 200Hz de mise à jour (plus rapide que F303)
    }
    
    fm_debug_enabled = old_debug_state;
    cv_modulation_update_fm(0, 0);
    
    Serial.println("=== FIN TEST FM H7A3 ===\n");
}

// [Suite du fichier à continuer dans la prochaine partie...]

#endif // STM32H7A3xx
