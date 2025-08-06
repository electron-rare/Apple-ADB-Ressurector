/**
 * @file hid_keyboard.cpp
 * @brief Implémentation des fonctionnalités HID pour les claviers.
 * @part of Apple-ADB-Ressurector
 * Inspiré et basé sur le travail initial de Szymon Łopaciuk
 * https://github.com/szymonlopaciuk/stm32-adb2usb
 *
 *
 * @date 2025
 * @author Clément SAILLANT
 * Dépôt actuel : https://github.com/electron-rare/Apple-ADB-Ressurector
 * @license GNU GPL v3
 */

#include "hid_keyboard.h"
#ifdef ARDUINO_ARCH_STM32
#include "usbd_hid_composite_if.h"
#include "dac_cv_manager.h" // Gestionnaire centralisé DAC/CV/GATE
#endif
#ifdef ARDUINO_ARCH_ESP32
#include <BLEHIDDevice.h> // Ajout de l'inclusion manquante pour BLECharacteristic
extern bool isBleConnected; // Déclaration externe pour isBleConnected
extern BLECharacteristic* input_keyboard; // Déclaration externe pour input_keyboard
#endif
#include <Arduino.h>

/**
 * @brief Initialise le clavier HID.
 */
void hid_keyboard_init() {
#ifdef ARDUINO_ARCH_STM32
  Serial.println("Initialisation du clavier HID USB...");
  HID_Composite_Init(HID_KEYBOARD);
  Serial.println("Clavier HID USB initialisé.");
#endif

#ifdef ARDUINO_ARCH_ESP32
  Serial.println("Initialisation du clavier HID Bluetooth...");
  // L'initialisation Bluetooth HID est déjà gérée dans `setupBluetoothHID` dans
  // main.cpp
  Serial.println("Clavier HID Bluetooth initialisé.");
#endif
}

/**
 * @brief Ferme le clavier HID.
 */
void hid_keyboard_close() {
#ifdef ARDUINO_ARCH_STM32
  Serial.println("Fermeture du clavier HID USB...");
  HID_Composite_DeInit(HID_KEYBOARD);
  Serial.println("Clavier HID USB fermé.");
#endif
#ifdef ARDUINO_ARCH_ESP32
  Serial.println("Fermeture du clavier HID Bluetooth...");
  // Aucune action spécifique nécessaire pour ESP32, car Bluetooth HID est géré
  // globalement.
  Serial.println("Clavier HID Bluetooth fermé.");
#endif
}

/**
 * @brief Envoie un rapport HID pour le clavier.
 *
 * @param report Pointeur vers le rapport HID à envoyer.
 */
void hid_keyboard_send_report(hid_key_report *report) {
  uint8_t buf[8] = {report->modifiers, 0,
                    report->keys[0],   report->keys[1],
                    report->keys[2],   report->keys[3],
                    report->keys[4],   report->keys[5]};

  Serial.print("Envoi du rapport HID clavier - Modificateurs: ");
  Serial.print(report->modifiers, HEX);
  Serial.print(", Touches: ");
  for (int i = 0; i < KEY_REPORT_KEYS_COUNT; i++) {
    Serial.print(report->keys[i], HEX);
    if (i < KEY_REPORT_KEYS_COUNT - 1)
      Serial.print(", ");
  }
  Serial.println();

#ifdef ARDUINO_ARCH_STM32
  // Traitement CV pour clavier musical
  #ifdef KEYBOARD_CV_ENABLED
  hid_keyboard_process_cv_output(report);
  #endif
  
  HID_Composite_keyboard_sendReport(buf, 8);
#endif

#ifdef ARDUINO_ARCH_ESP32
  if (isBleConnected) {
    input_keyboard->setValue(buf, sizeof(buf));
    input_keyboard->notify();
  }
#endif
}

/**
 * @brief Met à jour les touches du rapport HID à partir d'un registre ADB.
 *
 * @param report Pointeur vers le rapport HID.
 * @param key_press Données du registre ADB.
 * @return true si le rapport a été modifié, false sinon.
 */
bool hid_keyboard_set_keys_from_adb_register(
    hid_key_report *report, adb_data<adb_kb_keypress> key_press) {
  Serial.print("Mise à jour des touches HID depuis le registre ADB - Raw: ");
  Serial.println(key_press.raw, HEX);

  if (key_press.raw == ADBKey::KeyCode::POWER_DOWN)
    return hid_keyboard_update_key_in_report(report, ADB_KEY_POWER, false);
  else if (key_press.raw == ADBKey::KeyCode::POWER_UP)
    return hid_keyboard_update_key_in_report(report, ADB_KEY_POWER, true);

  bool report_changed = false;

  uint8_t key0 = key_press.data.key0;
  if (ADBKeymap::isModifier(key0))
    report_changed = hid_keyboard_update_modifier_in_report(
        report, key0, key_press.data.released0);
  else
    report_changed = hid_keyboard_update_key_in_report(
        report, ADBKeymap::toHID(key0), key_press.data.released0);

  uint8_t key1 = key_press.data.key1;
  if (ADBKeymap::isModifier(key1))
    report_changed = hid_keyboard_update_modifier_in_report(
                         report, key1, key_press.data.released1) ||
                     report_changed;
  else
    report_changed =
        hid_keyboard_update_key_in_report(report, ADBKeymap::toHID(key1),
                                          key_press.data.released1) ||
        report_changed;

  return report_changed;
}

/**
 * @brief Met à jour une touche spécifique dans le rapport HID.
 *
 * @param report Pointeur vers le rapport HID.
 * @param hid_keycode Code HID de la touche.
 * @param released Indique si la touche est relâchée.
 * @return true si le rapport a été modifié, false sinon.
 */
bool hid_keyboard_update_key_in_report(hid_key_report *report,
                                       uint8_t hid_keycode, bool released) {
  Serial.print("Mise à jour d'une touche HID - Code: ");
  Serial.print(hid_keycode, HEX);
  Serial.print(", Relâché: ");
  Serial.println(released);

  if (hid_keycode == ADB_KEY_NONE)
    return false;

  if (released)
    return hid_keyboard_remove_key_from_report(report, hid_keycode);
  else
    return hid_keyboard_add_key_to_report(report, hid_keycode);
}

/**
 * @brief Ajoute une touche au rapport HID.
 *
 * @param report Pointeur vers le rapport HID.
 * @param hid_keycode Code HID de la touche.
 * @return true si la touche a été ajoutée, false sinon.
 */
bool hid_keyboard_add_key_to_report(hid_key_report *report,
                                    uint8_t hid_keycode) {
  Serial.print("Ajout d'une touche HID - Code: ");
  Serial.println(hid_keycode, HEX);

  int8_t free_slot = -1;

  for (uint8_t i = 0; i < KEY_REPORT_KEYS_COUNT; i++) {
    if (report->keys[i] == hid_keycode)
      return true;

    if (report->keys[i] == 0 && free_slot == -1)
      free_slot = i;
  }

  if (free_slot == -1)
    return false;

  report->keys[free_slot] = hid_keycode;
  return true;
}

/**
 * @brief Supprime une touche du rapport HID.
 *
 * @param report Pointeur vers le rapport HID.
 * @param hid_keycode Code HID de la touche.
 * @return true si la touche a été supprimée, false sinon.
 */
bool hid_keyboard_remove_key_from_report(hid_key_report *report,
                                         uint8_t hid_keycode) {
  Serial.print("Suppression d'une touche HID - Code: ");
  Serial.println(hid_keycode, HEX);

  bool report_changed = false;
  for (uint8_t i = 0; i < KEY_REPORT_KEYS_COUNT; i++) {
    if (report->keys[i] == hid_keycode) {
      report->keys[i] = 0;
      report_changed = true;
    }
  }
  return report_changed;
}

/**
 * @brief Met à jour les modificateurs dans le rapport HID.
 *
 * @param report Pointeur vers le rapport HID.
 * @param modifier Code du modificateur (ex. Shift, Ctrl).
 * @param pressed Indique si le modificateur est pressé (true) ou relâché
 * (false).
 * @return true si le rapport a été modifié, false sinon.
 */
bool hid_keyboard_update_modifier_in_report(hid_key_report *report,
                                            uint8_t adb_keycode,
                                            bool released) {
  Serial.print("Mise à jour d'un modificateur HID - ADB Keycode: ");
  Serial.print(adb_keycode, HEX);
  Serial.print(", Relâché: ");
  Serial.println(released);

  auto update_modifier = [released, report](uint8_t mask) {
    // Vérifie si le modificateur est déjà dans l'état souhaité
    if (released == !(report->modifiers & mask))
      return false;

    // Met à jour le modificateur
    if (!released)
      report->modifiers |= mask; // Active le modificateur
    else
      report->modifiers &= ~mask; // Désactive le modificateur

    return true;
  };

  // Correspondance des codes ADB avec les modificateurs HID
  if (adb_keycode == ADBKey::KeyCode::LEFT_SHIFT)
    return update_modifier(KEY_MOD_LSHIFT);
  if (adb_keycode == ADBKey::KeyCode::RIGHT_SHIFT)
    return update_modifier(KEY_MOD_RSHIFT);
  if (adb_keycode == ADBKey::KeyCode::LEFT_CONTROL)
    return update_modifier(KEY_MOD_LCTRL);
  if (adb_keycode == ADBKey::KeyCode::RIGHT_CONTROL)
    return update_modifier(KEY_MOD_RCTRL);
  if (adb_keycode == ADBKey::KeyCode::LEFT_OPTION)
    return update_modifier(KEY_MOD_LALT);
  if (adb_keycode == ADBKey::KeyCode::RIGHT_OPTION)
    return update_modifier(KEY_MOD_RALT);
  if (adb_keycode == ADBKey::KeyCode::LEFT_COMMAND)
    return update_modifier(KEY_MOD_LMETA);
  if (adb_keycode == ADBKey::KeyCode::RIGHT_COMMAND)
    return update_modifier(KEY_MOD_RMETA);

  Serial.println("Modificateur inconnu.");
  return false; // Aucun changement
}

#ifdef ARDUINO_ARCH_STM32
#ifdef KEYBOARD_CV_ENABLED

// Variables pour le suivi des notes jouées (polyphonie partielle)
static uint8_t last_played_note_cv1 = 255; // 255 = aucune note sur CV1
static uint8_t last_played_note_cv2 = 255; // 255 = aucune note sur CV2
static bool gate_active = false;

/**
 * @brief Table de correspondance ADB vers notes MIDI
 * Mapping inspiré du layout QWERTY comme clavier de piano
 */
static const struct {
    uint8_t adb_key;
    uint8_t midi_note;
    uint8_t cv_channel; // 1 = CV1, 2 = CV2
} adb_to_midi_map[] = {
    // Rangée du bas (touches blanches) - Do à Si → CV1 (voix principale)
    {0x00, KEY_NOTE_C4, 1},      // A = Do
    {0x01, KEY_NOTE_D4, 1},      // S = Ré  
    {0x02, KEY_NOTE_E4, 1},      // D = Mi
    {0x03, KEY_NOTE_F4, 1},      // F = Fa
    {0x04, KEY_NOTE_G4, 1},      // G = Sol
    {0x05, KEY_NOTE_A4, 1},      // H = La
    {0x06, KEY_NOTE_B4, 1},      // J = Si
    
    // Rangée du haut (touches noires - dièses) → CV2 (voix harmonique)
    {0x0C, KEY_NOTE_C4_SHARP, 2}, // Q = Do#
    {0x0D, KEY_NOTE_D4_SHARP, 2}, // W = Ré#
    {0x0F, KEY_NOTE_F4_SHARP, 2}, // R = Fa# (pas de Mi#)
    {0x10, KEY_NOTE_G4_SHARP, 2}, // T = Sol#
    {0x11, KEY_NOTE_A4_SHARP, 2}, // Y = La#
    
    // Octave supérieure (touches numériques) → CV2 (voix lead)
    {0x1D, KEY_NOTE_C4 + 12, 2}, // 1 = Do (octave +1)
    {0x1E, KEY_NOTE_D4 + 12, 2}, // 2 = Ré (octave +1)
    {0x1F, KEY_NOTE_E4 + 12, 2}, // 3 = Mi (octave +1)
    {0x20, KEY_NOTE_F4 + 12, 2}, // 4 = Fa (octave +1)
    {0x21, KEY_NOTE_G4 + 12, 2}, // 5 = Sol (octave +1)
    {0x23, KEY_NOTE_A4 + 12, 2}, // 6 = La (octave +1)
    {0x22, KEY_NOTE_B4 + 12, 2}, // 7 = Si (octave +1)
};

/**
 * @brief Convertit un code de touche ADB en note MIDI et canal CV
 */
uint8_t hid_keyboard_adb_to_midi_note(uint8_t adb_key, uint8_t* cv_channel) {
    for (int i = 0; i < sizeof(adb_to_midi_map) / sizeof(adb_to_midi_map[0]); i++) {
        if (adb_to_midi_map[i].adb_key == adb_key) {
            if (cv_channel) *cv_channel = adb_to_midi_map[i].cv_channel;
            return adb_to_midi_map[i].midi_note;
        }
    }
    return 255; // Pas de correspondance
}

/**
 * @brief Convertit une note MIDI en valeur CV DAC
 */
uint16_t hid_keyboard_midi_note_to_cv(uint8_t midi_note) {
    if (midi_note > 127) return 0;
    
    // Conversion MIDI vers CV : 1V/octave standard
    // Note MIDI 60 (Do central) = 2V (environ DAC 2480)
    // Note MIDI 0 = 0V (DAC 0)
    // Note MIDI 127 = ~10.5V (mais limité à 3.3V donc DAC 4095)
    
    // Formule : CV = (note_midi / 12) * (4095 / 10) 
    // Cela donne environ 1V par octave dans la plage 0-3.3V
    uint16_t cv_value = (uint16_t)((midi_note * 4095.0) / 120.0);
    
    if (cv_value > 4095) cv_value = 4095;
    return cv_value;
}

/**
 * @brief Traite les touches pour la sortie CV musicale avec modulation de pitch par souris
 */
void hid_keyboard_process_cv_output(hid_key_report* report) {
    // Rechercher les notes actives pour CV1 et CV2
    uint8_t current_note_cv1 = 255;
    uint8_t current_note_cv2 = 255;
    
    for (int i = 0; i < KEY_REPORT_KEYS_COUNT; i++) {
        if (report->keys[i] != 0) {
            uint8_t cv_channel = 0;
            uint8_t midi_note = hid_keyboard_adb_to_midi_note(report->keys[i], &cv_channel);
            if (midi_note != 255) {
                if (cv_channel == 1 && current_note_cv1 == 255) {
                    current_note_cv1 = midi_note;
                } else if (cv_channel == 2 && current_note_cv2 == 255) {
                    current_note_cv2 = midi_note;
                }
            }
        }
    }
    
    // Accès aux variables partagées de la souris
    extern uint16_t current_cv1_value; // Valeur CV1 avec modulation souris
    extern uint16_t current_cv2_value; // Valeur CV2 avec modulation souris
    extern DAC_HandleTypeDef hdac1;
    
    // Variables pour debug
    bool cv1_updated = false;
    bool cv2_updated = false;
    
    // Traitement CV1 (voix principale) avec portamento
    if (current_note_cv1 != 255) {
        uint16_t base_cv_value = hid_keyboard_midi_note_to_cv(current_note_cv1);
        
        // Utiliser le gestionnaire DAC centralisé pour le portamento
        dac_cv_start_portamento(1, base_cv_value);
        cv1_updated = true;
        
        if (current_note_cv1 != last_played_note_cv1) {
            last_played_note_cv1 = current_note_cv1;
            Serial.print("CV1 (voix principale) - Note MIDI: ");
            Serial.print(current_note_cv1);
            Serial.print(" CV cible: ");
            Serial.print(base_cv_value);
            Serial.print(" (");
            Serial.print((float)(base_cv_value * 3.3 / 4095.0), 2);
            Serial.println("V) [Portamento actif]");
        }
    } else if (last_played_note_cv1 != 255) {
        last_played_note_cv1 = 255;
        Serial.println("CV1 OFF - Voix principale arrêtée");
    }
    
    // Traitement CV2 (voix harmonique/lead) avec portamento
    if (current_note_cv2 != 255) {
        uint16_t base_cv_value = hid_keyboard_midi_note_to_cv(current_note_cv2);
        
        // Utiliser le gestionnaire DAC centralisé pour le portamento
        dac_cv_start_portamento(2, base_cv_value);
        cv2_updated = true;
        
        if (current_note_cv2 != last_played_note_cv2) {
            last_played_note_cv2 = current_note_cv2;
            Serial.print("CV2 (voix harmonique) - Note MIDI: ");
            Serial.print(current_note_cv2);
            Serial.print(" CV cible: ");
            Serial.print(base_cv_value);
            Serial.print(" (");
            Serial.print((float)(base_cv_value * 3.3 / 4095.0), 2);
            Serial.println("V) [Portamento actif]");
        }
    } else if (last_played_note_cv2 != 255) {
        last_played_note_cv2 = 255;
        Serial.println("CV2 OFF - Voix harmonique arrêtée");
    }
    
    // Gestion du GATE (actif si au moins une note est pressée)
    bool should_gate_be_active = (current_note_cv1 != 255) || (current_note_cv2 != 255);
    
    if (should_gate_be_active && !gate_active) {
        digitalWrite(PA0, HIGH); // GATE_PIN
        gate_active = true;
        Serial.println("GATE ON - Notes actives");
    } else if (!should_gate_be_active && gate_active) {
        digitalWrite(PA0, LOW); // GATE_PIN
        gate_active = false;
        Serial.println("GATE OFF - Aucune note");
    }
}

#endif // KEYBOARD_CV_ENABLED
#endif // ARDUINO_ARCH_STM32