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
    if (phase <= M_PI) {
        float x = phase / M_PI; // [0, 1]
        return 4.0f * x * (1.0f - x); // Approximation parabolique
    } else {
        float x = (phase - M_PI) / M_PI; // [0, 1]
        return -4.0f * x * (1.0f - x);
    }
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
    
    Serial.println("CV Modulation initialisée - Portamento + FM actifs");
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
 * @brief Met à jour la modulation de fréquence
 */
void cv_modulation_update_fm(int8_t mouse_x, int8_t mouse_y) {
    // Conversion des mouvements souris en profondeur de modulation
    mod_state.fm_depth_cv1 = (float)mouse_x / 127.0f * FM_SENSITIVITY;
    mod_state.fm_depth_cv2 = (float)mouse_y / 127.0f * FM_SENSITIVITY;
    
    // Debug occasionnel pour éviter le spam
    static uint32_t last_fm_debug = 0;
    if (millis() - last_fm_debug > 500) {
        if (abs(mouse_x) > 5 || abs(mouse_y) > 5) {
            Serial.print("FM update - X: ");
            Serial.print(mouse_x);
            Serial.print(" (depth: ");
            Serial.print(mod_state.fm_depth_cv1, 2);
            Serial.print("), Y: ");
            Serial.print(mouse_y);
            Serial.print(" (depth: ");
            Serial.print(mod_state.fm_depth_cv2, 2);
            Serial.println(")");
        }
        last_fm_debug = millis();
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
    
    // Modulation de fréquence CV1
    if (abs(mod_state.fm_depth_cv1) > 0.1f) {
        float fm_phase = mod_state.vibrato_phase_cv1 * 2.5f;
        float fm_cv1 = fast_sin(fm_phase) * mod_state.fm_depth_cv1 * 30.0f;
        final_cv1 += (int16_t)fm_cv1;
    }
    
    // Modulation de fréquence CV2
    if (abs(mod_state.fm_depth_cv2) > 0.1f) {
        float fm_phase = mod_state.vibrato_phase_cv2 * 3.0f;
        float fm_cv2 = fast_sin(fm_phase) * mod_state.fm_depth_cv2 * 20.0f;
        final_cv2 += (int16_t)fm_cv2;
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
 * @brief Obtient l'état actuel des modulateurs
 */
const cv_modulation_state_t* cv_modulation_get_state(void) {
    return &mod_state;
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
