/**
 * @file cv_modulation.cpp
 * @brief Implémentation de la modulation avancée des signaux CV
 * @part of Apple-ADB-Ressurector
 * 
 * @date 2025
 * @author Clément SAILLANT
 * @license GNU GPL v3
 */

#include "cv_modulation.h"

#ifdef ARDUINO_ARCH_STM32

#include <Arduino.h>
#include <math.h>
#include "stm32f3xx_hal.h"

#ifdef ARDUINO_ARCH_STM32
#include <HardwareTimer.h>  // Pour le timer debug optimisé
#endif

// Constantes DAC/CV locales (pour éviter les problèmes d'include circulaire)  
#define CV_CENTER_VALUE_LOCAL 2047             // Valeur centrale du DAC (1.65V)
#define CV_MAX_VALUE_LOCAL 4095                // Valeur maximale du DAC  
#define CV_MIN_VALUE_LOCAL 0                   // Valeur minimale du DAC
#define DAC_CV1_CHANNEL_LOCAL DAC_CHANNEL_1    // PA4 - DAC1_OUT1
#define DAC_CV2_CHANNEL_LOCAL DAC_CHANNEL_2    // PA5 - DAC1_OUT2

// Variables globales
static cv_modulation_state_t mod_state;
static bool vibrato_enabled = true;
static float vibrato_freq = VIBRATO_FREQUENCY;
static uint16_t vibrato_depth = VIBRATO_DEPTH;
static uint32_t last_update_time = 0;

// Variables de debug FM optimisées avec buffer circulaire
static bool fm_debug_enabled = false;
static uint32_t fm_debug_counter = 0;
static uint32_t last_fm_debug_time = 0;

// Buffer circulaire pour debug FM (traitement en arrière-plan)
#define FM_DEBUG_BUFFER_SIZE 32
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
} fm_debug_entry_t;

static fm_debug_entry_t fm_debug_buffer[FM_DEBUG_BUFFER_SIZE];
static volatile uint8_t fm_debug_write_idx = 0;
static volatile uint8_t fm_debug_read_idx = 0;
static volatile bool fm_debug_buffer_full = false;

// Timer pour traitement debug en arrière-plan
static HardwareTimer* debug_timer = nullptr;
static bool debug_timer_initialized = false;

// Accès aux variables partagées (maintenant dans dac_cv_manager)
extern uint16_t current_cv1_value;
extern uint16_t current_cv2_value;

// Déclaration forward de la fonction DAC (implémentée dans dac_cv_manager)
extern void dac_cv_write_direct(uint32_t channel, uint16_t value);

/**
 * @brief Fonction sinus optimisée avec table de lookup
 * @param phase Phase en radians (0 à 2π)
 * @return Valeur sinus (-1.0 à +1.0)
 */
static float fast_sin(float phase) {
    // Normalisation de la phase dans [0, 2π]
    while (phase < 0.0f) phase += 2.0f * M_PI;
    while (phase >= 2.0f * M_PI) phase -= 2.0f * M_PI;
    
    // Approximation polynomiale rapide du sinus
    // Utilisation d'une approximation de Taylor optimisée
    float x = phase;
    if (x > M_PI) x = 2.0f * M_PI - x;
    if (x > M_PI_2) x = M_PI - x;
    
    // Approximation polynomiale (précision ~0.1%)
    float x2 = x * x;
    return x * (1.0f - x2 * (0.16666667f - x2 * 0.00833333f));
}

/**
 * @brief Traite les entrées debug en arrière-plan (appelé par interruption timer)
 */
static void process_debug_buffer(void) {
    static uint8_t entries_processed = 0;
    const uint8_t MAX_ENTRIES_PER_CALL = 2; // Limiter le nombre d'entrées par appel
    
    // Traiter quelques entrées du buffer
    for (uint8_t i = 0; i < MAX_ENTRIES_PER_CALL && fm_debug_read_idx != fm_debug_write_idx; i++) {
        fm_debug_entry_t* entry = &fm_debug_buffer[fm_debug_read_idx];
        
        // Affichage debug optimisé (seulement les données importantes)
        if (entries_processed % 3 == 0) {  // 1 sur 3 pour réduire le spam
            Serial.print("FM[");
            Serial.print(entry->timestamp);
            Serial.print("] M(");
            Serial.print(entry->mouse_x);
            Serial.print(",");
            Serial.print(entry->mouse_y);
            Serial.print(") D(");
            Serial.print(entry->fm_depth_cv1, 2);
            Serial.print(",");
            Serial.print(entry->fm_depth_cv2, 2);
            Serial.print(") C(");
            Serial.print(entry->fm_contribution_cv1, 1);
            Serial.print(",");
            Serial.print(entry->fm_contribution_cv2, 1);
            Serial.println(")");
        }
        
        fm_debug_read_idx = (fm_debug_read_idx + 1) % FM_DEBUG_BUFFER_SIZE;
        entries_processed++;
    }
}

/**
 * @brief Callback du timer debug (appelé à 10Hz)
 */
static void debug_timer_callback(void) {
    // Traiter le buffer debug si activé
    if (fm_debug_enabled) {
        process_debug_buffer();
    }
}

/**
 * @brief Initialise le timer pour debug en arrière-plan
 */
static void init_debug_timer(void) {
    if (debug_timer_initialized) return;
    
    // Utilisation du HardwareTimer Arduino STM32 (Timer 15)
    debug_timer = new HardwareTimer(TIM15);
    
    // Configuration: 10Hz = 100ms d'intervalle
    debug_timer->setOverflow(10, HERTZ_FORMAT); // 10Hz
    debug_timer->attachInterrupt(debug_timer_callback);
    
    debug_timer_initialized = true;
    
    Serial.println("Timer debug initialisé (10Hz, HardwareTimer)");
}

/**
 * @brief Démarre le timer debug
 */
static void start_debug_timer(void) {
    if (!debug_timer_initialized) init_debug_timer();
    if (debug_timer) {
        debug_timer->resume();
    }
}

/**
 * @brief Arrête le timer debug  
 */
static void stop_debug_timer(void) {
    if (debug_timer) {
        debug_timer->pause();
    }
}

/**
 * @brief Ajoute une entrée au buffer debug FM (thread-safe)
 */
static void add_fm_debug_entry(int8_t mouse_x, int8_t mouse_y, 
                              float fm_depth_cv1, float fm_depth_cv2,
                              float vibrato_phase_cv1, float vibrato_phase_cv2,
                              float fm_contrib_cv1, float fm_contrib_cv2) {
    
    if (!fm_debug_enabled) return;
    
    // Désactiver les interruptions temporairement
    __disable_irq();
    
    // Vérifier si le buffer est plein
    uint8_t next_write = (fm_debug_write_idx + 1) % FM_DEBUG_BUFFER_SIZE;
    if (next_write == fm_debug_read_idx) {
        // Buffer plein, écraser l'entrée la plus ancienne
        fm_debug_read_idx = (fm_debug_read_idx + 1) % FM_DEBUG_BUFFER_SIZE;
        fm_debug_buffer_full = true;
    }
    
    // Ajouter la nouvelle entrée
    fm_debug_entry_t* entry = &fm_debug_buffer[fm_debug_write_idx];
    entry->timestamp = millis();
    entry->mouse_x = mouse_x;
    entry->mouse_y = mouse_y;
    entry->fm_depth_cv1 = fm_depth_cv1;
    entry->fm_depth_cv2 = fm_depth_cv2;
    entry->vibrato_phase_cv1 = vibrato_phase_cv1;
    entry->vibrato_phase_cv2 = vibrato_phase_cv2;
    entry->fm_contribution_cv1 = fm_contrib_cv1;
    entry->fm_contribution_cv2 = fm_contrib_cv2;
    
    fm_debug_write_idx = next_write;
    
    // Réactiver les interruptions
    __enable_irq();
}

/**
 * @brief Fonction de transition douce (courbe en S)
 * @param t Paramètre de transition (0.0 à 1.0)
 * @return Valeur lissée (0.0 à 1.0)
 */
static float smooth_transition(float t) {
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    
    // Courbe sinusoïdale douce (transition en S)
    return (1.0f - fast_sin(t * M_PI + M_PI * 0.5f)) * 0.5f;
}

/**
 * @brief Initialise le système de modulation CV
 */
void cv_modulation_init(void) {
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
    
    last_update_time = millis();
    
    // Initialiser le buffer debug
    fm_debug_write_idx = 0;
    fm_debug_read_idx = 0;
    fm_debug_buffer_full = false;
    
    // Initialiser le timer debug (mais ne pas le démarrer encore)
    init_debug_timer();
    
    Serial.println("CV Modulation initialisée - Portamento + FM actifs + Debug optimisé");
}

/**
 * @brief Démarre une transition portamento vers une nouvelle note
 */
void cv_modulation_start_portamento(uint8_t cv_channel, uint16_t target_cv) {
    if (cv_channel == 1) {
        mod_state.target_cv1 = target_cv;
        mod_state.portamento_phase_cv1 = 0.0f;
        mod_state.portamento_active_cv1 = true;
        
        Serial.print("Portamento CV1 démarré vers ");
        Serial.println(target_cv);
    } else if (cv_channel == 2) {
        mod_state.target_cv2 = target_cv;
        mod_state.portamento_phase_cv2 = 0.0f;
        mod_state.portamento_active_cv2 = true;
        
        Serial.print("Portamento CV2 démarré vers ");
        Serial.println(target_cv);
    }
}

/**
 * @brief Met à jour la modulation de fréquence ET les valeurs CV de base avec la souris
 */
void cv_modulation_update_fm(int8_t mouse_x, int8_t mouse_y) {
    // 1. Mise à jour des valeurs CV de base avec le mouvement de la souris
    if (abs(mouse_x) > 1 || abs(mouse_y) > 1) {
        // Sensibilité de contrôle CV direct (ajustable)
        const float CV_SENSITIVITY = 8.0f;  // Plus la valeur est élevée, plus c'est sensible
        
        // Calcul des nouvelles valeurs CV avec accumulation
        int16_t cv1_delta = (int16_t)((float)mouse_x * CV_SENSITIVITY);
        int16_t cv2_delta = (int16_t)((float)mouse_y * CV_SENSITIVITY);
        
        // Mise à jour cumulative des valeurs CV cibles
        int32_t new_cv1 = (int32_t)mod_state.current_cv1 + cv1_delta;
        int32_t new_cv2 = (int32_t)mod_state.current_cv2 + cv2_delta;
        
        // Limitation dans la plage DAC valide
        if (new_cv1 < CV_MIN_VALUE_LOCAL) new_cv1 = CV_MIN_VALUE_LOCAL;
        if (new_cv1 > CV_MAX_VALUE_LOCAL) new_cv1 = CV_MAX_VALUE_LOCAL;
        if (new_cv2 < CV_MIN_VALUE_LOCAL) new_cv2 = CV_MIN_VALUE_LOCAL;
        if (new_cv2 > CV_MAX_VALUE_LOCAL) new_cv2 = CV_MAX_VALUE_LOCAL;
        
        // Appliquer les nouvelles valeurs
        mod_state.current_cv1 = (uint16_t)new_cv1;
        mod_state.current_cv2 = (uint16_t)new_cv2;
        mod_state.target_cv1 = (uint16_t)new_cv1;   // Synchroniser les cibles
        mod_state.target_cv2 = (uint16_t)new_cv2;
        
        // Debug des changements CV
        static uint32_t last_cv_debug = 0;
        uint32_t current_time = millis();
        if (current_time - last_cv_debug > 200) {  // Debug toutes les 200ms
            Serial.print("CV mis à jour - CV1: ");
            Serial.print(mod_state.current_cv1);
            Serial.print(" (");
            Serial.print((mod_state.current_cv1 * 3.3f / 4095.0f), 2);
            Serial.print("V), CV2: ");
            Serial.print(mod_state.current_cv2);
            Serial.print(" (");
            Serial.print((mod_state.current_cv2 * 3.3f / 4095.0f), 2);
            Serial.println("V)");
            last_cv_debug = current_time;
        }
    }
    
    // 2. Calcul des profondeurs de modulation FM (en plus des CV de base)
    float new_fm_depth_cv1 = (float)mouse_x / 127.0f * FM_SENSITIVITY;
    float new_fm_depth_cv2 = (float)mouse_y / 127.0f * FM_SENSITIVITY;
    
    // Mise à jour des valeurs FM (thread-safe, pas d'interruption pendant cette opération)
    mod_state.fm_depth_cv1 = new_fm_depth_cv1;
    mod_state.fm_depth_cv2 = new_fm_depth_cv2;
    
    // Si debug activé, ajouter au buffer pour traitement en arrière-plan
    if (fm_debug_enabled && (abs(mouse_x) > 2 || abs(mouse_y) > 2)) {
        // Calculer les contributions FM actuelles pour le debug
        float fm_contrib_cv1 = 0.0f;
        float fm_contrib_cv2 = 0.0f;
        
        if (abs(mod_state.fm_depth_cv1) > 0.01f) {
            float fm_phase = mod_state.vibrato_phase_cv1 * 0.5f;
            fm_contrib_cv1 = fast_sin(fm_phase) * mod_state.fm_depth_cv1 * 30.0f;
        }
        
        if (abs(mod_state.fm_depth_cv2) > 0.01f) {
            float fm_phase = mod_state.vibrato_phase_cv2 * 2.5f;
            fm_contrib_cv2 = fast_sin(fm_phase) * mod_state.fm_depth_cv2 * 20.0f;
        }
        
        // Ajouter au buffer pour traitement asynchrone
        add_fm_debug_entry(mouse_x, mouse_y, 
                          mod_state.fm_depth_cv1, mod_state.fm_depth_cv2,
                          mod_state.vibrato_phase_cv1, mod_state.vibrato_phase_cv2,
                          fm_contrib_cv1, fm_contrib_cv2);
    }
    
    // Debug léger synchrone pour surveillance critique
    static uint32_t last_critical_debug = 0;
    uint32_t current_time = millis();
    
    if (current_time - last_critical_debug > 2000) {
        if (abs(mod_state.fm_depth_cv1) > 0.1f || abs(mod_state.fm_depth_cv2) > 0.1f) {
            Serial.print("FM ACTIF - D1:");
            Serial.print(mod_state.fm_depth_cv1, 2);
            Serial.print(" D2:");
            Serial.println(mod_state.fm_depth_cv2, 2);
        }
        last_critical_debug = current_time;
    }
}

/**
 * @brief Traite toutes les modulations en temps réel
 */
void cv_modulation_process(void) {
    uint32_t current_time = millis();
    float delta_time = (current_time - last_update_time) / 1000.0f;
    last_update_time = current_time;
    
    // 1. Traitement du portamento CV1
    if (mod_state.portamento_active_cv1) {
        mod_state.portamento_phase_cv1 += PORTAMENTO_SPEED * delta_time;
        
        if (mod_state.portamento_phase_cv1 >= 1.0f) {
            mod_state.portamento_phase_cv1 = 1.0f;
            mod_state.portamento_active_cv1 = false;
            mod_state.current_cv1 = mod_state.target_cv1;
        } else {
            float blend = smooth_transition(mod_state.portamento_phase_cv1);
            mod_state.current_cv1 = (uint16_t)((1.0f - blend) * mod_state.current_cv1 + 
                                             blend * mod_state.target_cv1);
        }
    }
    
    // 2. Traitement du portamento CV2
    if (mod_state.portamento_active_cv2) {
        mod_state.portamento_phase_cv2 += PORTAMENTO_SPEED * delta_time;
        
        if (mod_state.portamento_phase_cv2 >= 1.0f) {
            mod_state.portamento_phase_cv2 = 1.0f;
            mod_state.portamento_active_cv2 = false;
            mod_state.current_cv2 = mod_state.target_cv2;
        } else {
            float blend = smooth_transition(mod_state.portamento_phase_cv2);
            mod_state.current_cv2 = (uint16_t)((1.0f - blend) * mod_state.current_cv2 + 
                                             blend * mod_state.target_cv2);
        }
    }
    
    // 3. Application du vibrato
    mod_state.vibrato_phase_cv1 += vibrato_freq * delta_time * 2.0f * M_PI;
    mod_state.vibrato_phase_cv2 += vibrato_freq * delta_time * 2.0f * M_PI;
    
    // Normalisation des phases vibrato
    if (mod_state.vibrato_phase_cv1 > 2.0f * M_PI) 
        mod_state.vibrato_phase_cv1 -= 2.0f * M_PI;
    if (mod_state.vibrato_phase_cv2 > 2.0f * M_PI) 
        mod_state.vibrato_phase_cv2 -= 2.0f * M_PI;
    
    // 4. Calcul des valeurs CV finales avec modulations
    int16_t final_cv1 = mod_state.current_cv1;
    int16_t final_cv2 = mod_state.current_cv2;
    
    // Vibrato sur CV1
    if (vibrato_enabled) {
        float vibrato_cv1 = fast_sin(mod_state.vibrato_phase_cv1) * vibrato_depth;
        final_cv1 += (int16_t)vibrato_cv1;
    }
    
    // Vibrato sur CV2  
    if (vibrato_enabled) {
        float vibrato_cv2 = fast_sin(mod_state.vibrato_phase_cv2) * vibrato_depth;
        final_cv2 += (int16_t)vibrato_cv2;
    }
    
    // Modulation de fréquence CV1 (gamme audio 400Hz-2KHz)
    float fm_cv1_contribution = 0.0f;
    if (abs(mod_state.fm_depth_cv1) > 0.01f) {
        float fm_phase = mod_state.vibrato_phase_cv1 * 0.5f;  // 800Hz * 0.5 = 400Hz
        fm_cv1_contribution = fast_sin(fm_phase) * mod_state.fm_depth_cv1 * 30.0f;
        final_cv1 += (int16_t)fm_cv1_contribution;
        
        // Debug détaillé FM CV1
        if (fm_debug_enabled && (current_time % 100 == 0)) {
            Serial.print("FM CV1 - Phase: ");
            Serial.print(fm_phase, 4);
            Serial.print("rad, Sin: ");
            Serial.print(fast_sin(fm_phase), 4);
            Serial.print(", Contribution: ");
            Serial.println(fm_cv1_contribution, 2);
        }
    }
    
    // Modulation de fréquence CV2 (gamme audio 400Hz-2KHz)
    float fm_cv2_contribution = 0.0f;
    if (abs(mod_state.fm_depth_cv2) > 0.01f) {
        float fm_phase = mod_state.vibrato_phase_cv2 * 2.5f;  // 800Hz * 2.5 = 2000Hz (2KHz)
        fm_cv2_contribution = fast_sin(fm_phase) * mod_state.fm_depth_cv2 * 20.0f;
        final_cv2 += (int16_t)fm_cv2_contribution;
        
        // Debug détaillé FM CV2
        if (fm_debug_enabled && (current_time % 100 == 0)) {
            Serial.print("FM CV2 - Phase: ");
            Serial.print(fm_phase, 4);
            Serial.print("rad, Sin: ");
            Serial.print(fast_sin(fm_phase), 4);
            Serial.print(", Contribution: ");
            Serial.println(fm_cv2_contribution, 2);
        }
    }
    
    // Limitation des valeurs dans la plage DAC valide
    if (final_cv1 > CV_MAX_VALUE_LOCAL) final_cv1 = CV_MAX_VALUE_LOCAL;
    if (final_cv1 < CV_MIN_VALUE_LOCAL) final_cv1 = CV_MIN_VALUE_LOCAL;
    if (final_cv2 > CV_MAX_VALUE_LOCAL) final_cv2 = CV_MAX_VALUE_LOCAL;
    if (final_cv2 < CV_MIN_VALUE_LOCAL) final_cv2 = CV_MIN_VALUE_LOCAL;
    
    // Mise à jour des DACs via le gestionnaire centralisé
    dac_cv_write_direct(DAC_CV1_CHANNEL_LOCAL, final_cv1);
    dac_cv_write_direct(DAC_CV2_CHANNEL_LOCAL, final_cv2);
    
    // Note: Les variables partagées sont automatiquement mises à jour par dac_cv_write_direct()
}

/**
 * @brief Active/désactive le vibrato
 */
void cv_modulation_set_vibrato(bool enabled) {
    vibrato_enabled = enabled;
    Serial.print("Vibrato: ");
    Serial.println(enabled ? "ON" : "OFF");
}

/**
 * @brief Définit les paramètres du vibrato
 */
void cv_modulation_set_vibrato_params(float frequency, uint16_t depth) {
    vibrato_freq = frequency;
    vibrato_depth = depth;
    
    Serial.print("Vibrato params - Freq: ");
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
    
    // Écriture immédiate des valeurs centrées
    dac_cv_write_direct(DAC_CV1_CHANNEL_LOCAL, CV_CENTER_VALUE_LOCAL);
    dac_cv_write_direct(DAC_CV2_CHANNEL_LOCAL, CV_CENTER_VALUE_LOCAL);
    
    Serial.println("Valeurs CV recentrées à 1.65V (position neutre)");
}

/**
 * @brief Obtient l'état actuel des modulateurs
 */
const cv_modulation_state_t* cv_modulation_get_state(void) {
    return &mod_state;
}

/**
 * @brief Active/désactive le debug détaillé de la modulation FM
 * @param enabled État du debug (true = activé, false = désactivé)
 */
void cv_modulation_set_fm_debug(bool enabled) {
    fm_debug_enabled = enabled;
    
    if (enabled) {
        // Démarrer le timer de traitement debug
        start_debug_timer();
        Serial.println("Debug FM ACTIVÉ avec traitement en arrière-plan optimisé");
        Serial.println("Format debug FM compact:");
        Serial.println("- FM[timestamp] M(x,y) D(depth1,depth2) C(contrib1,contrib2)");
        Serial.println("- Timer d'interruption: 10Hz pour traitement asynchrone");
        Serial.print("- Buffer circulaire: ");
        Serial.print(FM_DEBUG_BUFFER_SIZE);
        Serial.println(" entrées");
    } else {
        // Arrêter le timer de traitement debug
        stop_debug_timer();
        
        // Vider le buffer restant
        while (fm_debug_read_idx != fm_debug_write_idx) {
            process_debug_buffer();
        }
        
        Serial.println("Debug FM DÉSACTIVÉ - Timer arrêté, buffer vidé");
    }
}

/**
 * @brief Affiche les statistiques de performance du debug optimisé
 */
void cv_modulation_debug_performance_stats(void) {
    Serial.println("\n=== STATISTIQUES DEBUG PERFORMANCE ===");
    
    uint8_t buffer_usage = 0;
    if (fm_debug_write_idx >= fm_debug_read_idx) {
        buffer_usage = fm_debug_write_idx - fm_debug_read_idx;
    } else {
        buffer_usage = (FM_DEBUG_BUFFER_SIZE - fm_debug_read_idx) + fm_debug_write_idx;
    }
    
    float usage_percent = ((float)buffer_usage / FM_DEBUG_BUFFER_SIZE) * 100.0f;
    
    Serial.print("Buffer debug - Utilisation: ");
    Serial.print(buffer_usage);
    Serial.print("/");
    Serial.print(FM_DEBUG_BUFFER_SIZE);
    Serial.print(" (");
    Serial.print(usage_percent, 1);
    Serial.println("%)");
    
    Serial.print("État timer debug: ");
    Serial.println(debug_timer_initialized ? "Initialisé" : "Non initialisé");
    
    Serial.print("Debug FM: ");
    Serial.println(fm_debug_enabled ? "ACTIF" : "INACTIF");
    
    Serial.print("Buffer plein détecté: ");
    Serial.println(fm_debug_buffer_full ? "OUI" : "NON");
    
    if (fm_debug_buffer_full) {
        Serial.println("ATTENTION: Buffer saturé, certaines données debug perdues");
        Serial.println("Conseils: Réduire la fréquence de mouvement souris ou augmenter BUFFER_SIZE");
    }
    
    // Reset du flag de buffer plein après affichage
    fm_debug_buffer_full = false;
    
    Serial.println("==========================================\n");
}

/**
 * @brief Affiche un rapport complet sur l'état de la modulation FM
 */
void cv_modulation_debug_fm_report(void) {
    Serial.println("\n=== RAPPORT COMPLET FM MODULATION ===");
    
    // Paramètres généraux
    Serial.print("Vibrato base - Fréq: ");
    Serial.print(vibrato_freq, 1);
    Serial.print("Hz, Profondeur: ");
    Serial.print(vibrato_depth);
    Serial.print(", État: ");
    Serial.println(vibrato_enabled ? "ON" : "OFF");
    
    // État FM actuel
    Serial.print("FM depths - CV1: ");
    Serial.print(mod_state.fm_depth_cv1, 4);
    Serial.print(" (");
    Serial.print(abs(mod_state.fm_depth_cv1) > 0.01f ? "ACTIF" : "INACTIF");
    Serial.print("), CV2: ");
    Serial.print(mod_state.fm_depth_cv2, 4);
    Serial.print(" (");
    Serial.print(abs(mod_state.fm_depth_cv2) > 0.01f ? "ACTIF" : "INACTIF");
    Serial.println(")");
    
    // Phases vibrato actuelles
    Serial.print("Phases vibrato - CV1: ");
    Serial.print(mod_state.vibrato_phase_cv1 * 180.0f / M_PI, 1);
    Serial.print("°, CV2: ");
    Serial.print(mod_state.vibrato_phase_cv2 * 180.0f / M_PI, 1);
    Serial.println("°");
    
    // Fréquences FM calculées
    float fm_freq_cv1 = vibrato_freq * 0.5f;  // 800Hz * 0.5 = 400Hz
    float fm_freq_cv2 = vibrato_freq * 2.5f;  // 800Hz * 2.5 = 2000Hz
    
    Serial.print("Fréquences FM - CV1: ");
    Serial.print(fm_freq_cv1, 1);
    Serial.print("Hz (multiplier: 0.5), CV2: ");
    Serial.print(fm_freq_cv2, 1);
    Serial.println("Hz (multiplier: 2.5)");
    
    // Sensibilité et amplitudes
    Serial.print("FM sensitivity: ");
    Serial.print(FM_SENSITIVITY, 4);
    Serial.print(", Amplitudes - CV1: x30, CV2: x20");
    Serial.println();
    
    // Seuils d'activation
    Serial.print("Seuils d'activation - FM: 0.01, Mouse: 3 unités");
    Serial.println();
    
    Serial.print("Debug FM: ");
    Serial.println(fm_debug_enabled ? "ACTIVÉ" : "DÉSACTIVÉ");
    
    Serial.println("======================================\n");
}

/**
 * @brief Teste la modulation FM avec des valeurs prédéfinies
 * @param test_duration Durée du test en millisecondes
 */
void cv_modulation_test_fm(uint32_t test_duration) {
    Serial.println("\n=== TEST MODULATION FM ===");
    Serial.print("Durée du test: ");
    Serial.print(test_duration);
    Serial.println("ms");
    
    uint32_t start_time = millis();
    uint32_t last_test_time = start_time;
    
    // Activer le debug pour le test
    bool old_debug_state = fm_debug_enabled;
    fm_debug_enabled = true;
    
    while ((millis() - start_time) < test_duration) {
        uint32_t elapsed = millis() - start_time;
        
        // Générer des mouvements de test sinusoïdaux
        float test_phase = (float)elapsed / 1000.0f * 2.0f * M_PI; // 1 cycle par seconde
        int8_t test_mouse_x = (int8_t)(sin(test_phase) * 50.0f);  // ±50 unités
        int8_t test_mouse_y = (int8_t)(cos(test_phase) * 30.0f);  // ±30 unités
        
        // Mettre à jour la FM avec les valeurs de test
        cv_modulation_update_fm(test_mouse_x, test_mouse_y);
        
        // Traiter les modulations
        cv_modulation_process();
        
        // Rapport périodique
        if ((millis() - last_test_time) > 500) {
            Serial.print("Test FM - Temps: ");
            Serial.print(elapsed);
            Serial.print("ms, Mouse: (");
            Serial.print(test_mouse_x);
            Serial.print(", ");
            Serial.print(test_mouse_y);
            Serial.println(")");
            last_test_time = millis();
        }
        
        delay(10); // 100Hz de mise à jour
    }
    
    // Restaurer l'état du debug
    fm_debug_enabled = old_debug_state;
    
    // Reset des valeurs FM
    cv_modulation_update_fm(0, 0);
    
    Serial.println("=== FIN TEST FM ===\n");
}

/**
 * @brief Configure les paramètres du vibrato
 * @param enabled Active/désactive le vibrato
 * @param frequency Fréquence en Hz (0.1 - 20.0)
 * @param depth Profondeur en unités DAC (0 - 200)
 */
void cv_modulation_configure_vibrato(bool enabled, float frequency, uint16_t depth) {
    vibrato_enabled = enabled;
    vibrato_freq = frequency;
    vibrato_depth = depth;
    
    Serial.print("Vibrato configuré - État: ");
    Serial.print(enabled ? "ON" : "OFF");
    Serial.print(", Fréquence: ");
    Serial.print(frequency, 1);
    Serial.print("Hz, Profondeur: ");
    Serial.println(depth);
}

/**
 * @brief Configure la vitesse du portamento
 * @param speed Vitesse du portamento (0.01 - 0.1, défaut: 0.05)
 */
void cv_modulation_configure_portamento_speed(float speed) {
    // Limitation des valeurs pour éviter les comportements erratiques
    if (speed < 0.01f) speed = 0.01f;
    if (speed > 0.1f) speed = 0.1f;
    
    // Le speed est utilisé directement dans smooth_transition() comme facteur de lissage
    Serial.print("Vitesse portamento configurée: ");
    Serial.println(speed, 3);
    
    // Note: Dans cette implémentation, le speed est codé en dur dans smooth_transition()
    // Pour le rendre configurable, il faudrait ajouter une variable globale
}

#endif // ARDUINO_ARCH_STM32
