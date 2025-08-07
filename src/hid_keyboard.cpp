/**
 * @file hid_keyboard_h7a3.cpp
 * @brief Implémentation HID clavier pour STM32H7A3
 * @part of Apple-ADB-Ressurector
 * 
 * @date 2025
 * @license GNU GPL v3
 */

#include "hid_keyboard.h"
#include "cv_stubs.h"
#include <Arduino.h>
#include <string.h>

// Variables globales pour le clavier
static bool keyboard_initialized = false;
static uint32_t last_keyboard_activity = 0;

/**
 * @brief Initialise le clavier HID.
 */
void hid_keyboard_init() {
    if (keyboard_initialized) {
        return;
    }
    
    Serial.println("[HID-KB-H7A3] Initialisation du clavier HID");
    
    // Initialisation des stubs CV/DAC pour le clavier
    dac_cv_manager_init();
    
    // Configuration des canaux CV pour le clavier musical
    #ifdef KEYBOARD_CV_ENABLED
    // Stub simplifié pour les constantes manquantes
    // dac_cv_set_channel_config(1, 1); // CV1 pour notes
    // dac_cv_set_channel_config(2, 2); // CV2 pour gate
    #endif
    
    keyboard_initialized = true;
    last_keyboard_activity = millis();
    
    Serial.println("[HID-KB-H7A3] Clavier HID initialisé avec succès");
}

/**
 * @brief Ferme le clavier HID.
 */
void hid_keyboard_close() {
    if (!keyboard_initialized) {
        return;
    }
    
    Serial.println("[HID-KB-H7A3] Fermeture du clavier HID");
    
    // Reset des sorties CV
    #ifdef KEYBOARD_CV_ENABLED
    dac_cv_reset_values();
    #endif
    
    keyboard_initialized = false;
    
    Serial.println("[HID-KB-H7A3] Clavier HID fermé");
}

/**
 * @brief Envoie un rapport HID pour le clavier.
 * 
 * @param report Pointeur vers le rapport HID à envoyer.
 */
void hid_keyboard_send_report(hid_key_report_kbd* report) {
    if (!report || !keyboard_initialized) {
        return;
    }
    
    // Stub pour l'envoi HID USB - à implémenter avec USBD
    Serial.print("[HID-KB-H7A3] Envoi rapport clavier - Mods: 0x");
    Serial.print(report->modifiers, HEX);
    Serial.print(" Touches: ");
    
    for (int i = 0; i < KEY_REPORT_KEYS_COUNT; i++) {
        if (report->keys[i] != 0) {
            Serial.print("0x");
            Serial.print(report->keys[i], HEX);
            Serial.print(" ");
        }
    }
    Serial.println();
    
    // Traitement des sorties CV pour clavier musical
    #ifdef KEYBOARD_CV_ENABLED
    hid_keyboard_process_cv_output(report);
    #endif
    
    last_keyboard_activity = millis();
    
    // TODO: Implémenter l'envoi USB réel avec USBD_HID_SendReport
    // USBD_HID_SendReport(&hUsbDeviceFS, (uint8_t*)report, sizeof(hid_key_report_kbd));
}

/**
 * @brief Met à jour les touches du rapport HID à partir d'un registre ADB.
 * 
 * @param report Pointeur vers le rapport HID.
 * @param reg Données du registre ADB.
 * @return true si le rapport a été modifié, false sinon.
 */
bool hid_keyboard_set_keys_from_adb_register(hid_key_report_kbd* report, adb_data<adb_kb_keypress> reg) {
    if (!report) {
        return false;
    }
    
    bool modified = false;
    
    // Reset du rapport
    memset(report, 0, sizeof(hid_key_report_kbd));
    
    // Traitement des données ADB - stub simplifié pour éviter erreurs de compilation
    modified = true; // Toujours modifié pour le moment
    
    return modified;
}

/**
 * @brief Met à jour une touche spécifique dans le rapport HID.
 * 
 * @param report Pointeur vers le rapport HID.
 * @param hid_keycode Code HID de la touche.
 * @param released Indique si la touche est relâchée.
 * @return true si le rapport a été modifié, false sinon.
 */
bool hid_keyboard_update_key_in_report(hid_key_report_kbd* report, uint8_t hid_keycode, bool released) {
    if (!report) {
        return false;
    }
    
    if (released) {
        return hid_keyboard_remove_key_from_report(report, hid_keycode);
    } else {
        return hid_keyboard_add_key_to_report(report, hid_keycode);
    }
}

/**
 * @brief Ajoute une touche au rapport HID.
 * 
 * @param report Pointeur vers le rapport HID.
 * @param hid_keycode Code HID de la touche.
 * @return true si la touche a été ajoutée, false sinon.
 */
bool hid_keyboard_add_key_to_report(hid_key_report_kbd* report, uint8_t hid_keycode) {
    if (!report || hid_keycode == 0) {
        return false;
    }
    
    // Vérifier si la touche est déjà présente
    for (int i = 0; i < KEY_REPORT_KEYS_COUNT; i++) {
        if (report->keys[i] == hid_keycode) {
            return false; // Déjà présente
        }
    }
    
    // Trouver un slot libre
    for (int i = 0; i < KEY_REPORT_KEYS_COUNT; i++) {
        if (report->keys[i] == 0) {
            report->keys[i] = hid_keycode;
            return true;
        }
    }
    
    return false; // Pas de slot libre
}

/**
 * @brief Supprime une touche du rapport HID.
 * 
 * @param report Pointeur vers le rapport HID.
 * @param hid_keycode Code HID de la touche.
 * @return true si la touche a été supprimée, false sinon.
 */
bool hid_keyboard_remove_key_from_report(hid_key_report_kbd* report, uint8_t hid_keycode) {
    if (!report || hid_keycode == 0) {
        return false;
    }
    
    bool found = false;
    
    // Trouver et supprimer la touche
    for (int i = 0; i < KEY_REPORT_KEYS_COUNT; i++) {
        if (report->keys[i] == hid_keycode) {
            report->keys[i] = 0;
            found = true;
            break;
        }
    }
    
    return found;
}

/**
 * @brief Met à jour les modificateurs dans le rapport HID.
 * 
 * @param report Pointeur vers le rapport HID.
 * @param modifier Code du modificateur (ex. Shift, Ctrl).
 * @param pressed Indique si le modificateur est pressé (true) ou relâché (false).
 * @return true si le rapport a été modifié, false sinon.
 */
bool hid_keyboard_update_modifier_in_report(hid_key_report_kbd* report, uint8_t modifier, bool pressed) {
    if (!report) {
        return false;
    }
    
    uint8_t old_modifiers = report->modifiers;
    
    if (pressed) {
        report->modifiers |= modifier;
    } else {
        report->modifiers &= ~modifier;
    }
    
    return (old_modifiers != report->modifiers);
}

#ifdef KEYBOARD_CV_ENABLED

/**
 * @brief Convertit un code de touche ADB en note MIDI avec canal CV
 */
uint8_t hid_keyboard_adb_to_midi_note(uint8_t adb_key, uint8_t* cv_channel) {
    // Stub simplifié
    if (cv_channel) *cv_channel = 1;
    return 60; // Do central par défaut
}

/**
 * @brief Convertit une note MIDI en valeur CV DAC
 */
uint16_t hid_keyboard_midi_note_to_cv(uint8_t midi_note) {
    return 2048; // Valeur par défaut au milieu
}

/**
 * @brief Traite les touches pour la sortie CV musicale
 */
void hid_keyboard_process_cv_output(hid_key_report_kbd* report) {
    if (!report) {
        return;
    }
    
    // Stub pour traitement CV - à développer
    // dac_cv_update_outputs(); // Fonction non disponible
}

#endif // KEYBOARD_CV_ENABLED
