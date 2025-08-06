/**
 * @file hid_midi.cpp
 * @brief Implémentation de l'interface HID MIDI pour STM32F3 et ESP32
 * @part of Apple-ADB-Ressurector
 * 
 * @date 2025
 * @author Clément SAILLANT
 * @license GNU GPL v3
 */

#include "hid_midi.h"
#include <string.h>
#include <stdlib.h>

#ifdef ARDUINO_ARCH_STM32
#include "usbd_hid_composite_if.h"
#include "ADBKeymap.h"
#include "stm32f3xx_hal.h"
#endif

#ifdef ARDUINO_ARCH_ESP32
#include <BLEHIDDevice.h>
#include <BLECharacteristic.h>
#include <Arduino.h>
extern BLECharacteristic* input_midi;
extern bool isBleConnected;
#endif

// Configuration par défaut des canaux MIDI
static midi_channels_config_t midi_config = {
    .keyboard_channel = 1,
    .mouse_channel = 2, 
    .cv1_channel = 3,
    .cv2_channel = 4
};

// État des notes MIDI
static midi_notes_state_t notes_state = {0};
static bool debug_enabled = false;

// Configuration de l'arpégiateur
static bool arpeggiator_enabled = false;
static uint8_t arpeggiator_tempo = 120;
static uint8_t arpeggiator_pattern = 0;
static uint32_t last_arp_time = 0;
static uint8_t arp_step = 0;

// Transposition globale
static int8_t global_transpose = 0;

// Contrôleurs souris (valeurs cumulatives)
static int16_t mouse_cc_x = 64;  // Centre = 64
static int16_t mouse_cc_y = 64;  // Centre = 64

// Mapping ADB vers notes MIDI - Initialisation manuelle pour compatibilité C++
static uint16_t ADB_TO_MIDI_MAP[256] = {0}; // Tableau initialisé à zéro

// Fonction d'initialisation du mapping MIDI
static void init_adb_midi_mapping(void) {
    // Rangée QWERTY (octave 4)
    ADB_TO_MIDI_MAP[0x0C] = 60;  // Q -> C4 (Do)
    ADB_TO_MIDI_MAP[0x0D] = 62;  // W -> D4 (Ré) 
    ADB_TO_MIDI_MAP[0x0E] = 64;  // E -> E4 (Mi)
    ADB_TO_MIDI_MAP[0x0F] = 65;  // R -> F4 (Fa)
    ADB_TO_MIDI_MAP[0x11] = 67;  // T -> G4 (Sol)
    ADB_TO_MIDI_MAP[0x10] = 69;  // Y -> A4 (La)
    ADB_TO_MIDI_MAP[0x20] = 71;  // U -> B4 (Si)
    
    // Rangée ASDFGHJ (octave 3)
    ADB_TO_MIDI_MAP[0x00] = 48;  // A -> C3
    ADB_TO_MIDI_MAP[0x01] = 50;  // S -> D3
    ADB_TO_MIDI_MAP[0x02] = 52;  // D -> E3
    ADB_TO_MIDI_MAP[0x03] = 53;  // F -> F3
    ADB_TO_MIDI_MAP[0x05] = 55;  // G -> G3
    ADB_TO_MIDI_MAP[0x04] = 57;  // H -> A3  
    ADB_TO_MIDI_MAP[0x26] = 59;  // J -> B3
    
    // Touches numériques (octave 5)
    ADB_TO_MIDI_MAP[0x1D] = 72;  // 0 -> C5
    ADB_TO_MIDI_MAP[0x12] = 74;  // 1 -> D5
    ADB_TO_MIDI_MAP[0x13] = 76;  // 2 -> E5
    ADB_TO_MIDI_MAP[0x14] = 77;  // 3 -> F5
    ADB_TO_MIDI_MAP[0x15] = 79;  // 4 -> G5
    ADB_TO_MIDI_MAP[0x17] = 81;  // 5 -> A5
    ADB_TO_MIDI_MAP[0x16] = 83;  // 6 -> B5
    ADB_TO_MIDI_MAP[0x1A] = 84;  // 7 -> C6
    ADB_TO_MIDI_MAP[0x1C] = 86;  // 8 -> D6
    ADB_TO_MIDI_MAP[0x19] = 88;  // 9 -> E6
}

/**
 * @brief Initialise l'interface HID MIDI
 */
void hid_midi_init(void) {
    // Initialiser le mapping ADB vers MIDI
    init_adb_midi_mapping();
    
    // Réinitialisation de l'état des notes
    memset(&notes_state, 0, sizeof(notes_state));
    
    // Configuration des canaux par défaut
    midi_config.keyboard_channel = 1;
    midi_config.mouse_channel = 2;
    midi_config.cv1_channel = 3;
    midi_config.cv2_channel = 4;
}

/**
 * @brief Ferme l'interface HID MIDI
 */
void hid_midi_close(void) {
    // Envoyer All Notes Off sur tous les canaux
    for (uint8_t ch = 1; ch <= 16; ch++) {
        hid_midi_all_notes_off(ch);
    }
}

/**
 * @brief Configure les canaux MIDI
 */
void hid_midi_configure_channels(const midi_channels_config_t* config) {
    if (config) {
        midi_config = *config;
    }
}

/**
 * @brief Envoie un message MIDI via HID
 */
static void send_midi_message(uint8_t status, uint8_t data1, uint8_t data2) {
    uint8_t midi_packet[4] = {
        0x09,  // Cable number + Code Index Number (Note-on/Note-off)
        status,
        data1,
        data2
    };
    
    // Ajuster le CIN selon le type de message
    if ((status & 0xF0) == MIDI_NOTE_ON) {
        midi_packet[0] = 0x09; // Note On
    } else if ((status & 0xF0) == MIDI_NOTE_OFF) {
        midi_packet[0] = 0x08; // Note Off
    } else if ((status & 0xF0) == MIDI_CONTROL_CHANGE) {
        midi_packet[0] = 0x0B; // Control Change
    } else if ((status & 0xF0) == MIDI_PITCH_BEND) {
        midi_packet[0] = 0x0E; // Pitch Bend
    }
    
#ifdef ARDUINO_ARCH_STM32
    // Envoyer via HID Composite (à implémenter dans usbd_hid_composite_if)
    // HID_Composite_midi_sendReport(midi_packet, 4);
#endif

#ifdef ARDUINO_ARCH_ESP32
    if (isBleConnected && input_midi) {
        input_midi->setValue(midi_packet, 4);
        input_midi->notify();
    }
#endif
}

/**
 * @brief Envoie un message Note On
 */
void hid_midi_note_on(uint8_t channel, uint8_t note, uint8_t velocity) {
    if (channel == 0 || channel > 16) return;
    if (note > 127 || velocity > 127) return;
    
    // Appliquer la transposition
    int16_t transposed_note = note + global_transpose;
    if (transposed_note < 0 || transposed_note > 127) return;
    
    uint8_t status = MIDI_NOTE_ON | (channel - 1);
    send_midi_message(status, (uint8_t)transposed_note, velocity);
    
    // Mettre à jour l'état des notes
    notes_state.active_notes[channel - 1] = (uint8_t)transposed_note;
    notes_state.note_count[channel - 1]++;
#ifdef ARDUINO_ARCH_STM32
    notes_state.last_note_time[channel - 1] = HAL_GetTick();
#endif
#ifdef ARDUINO_ARCH_ESP32
    notes_state.last_note_time[channel - 1] = millis();
#endif
}

/**
 * @brief Envoie un message Note Off
 */
void hid_midi_note_off(uint8_t channel, uint8_t note, uint8_t velocity) {
    if (channel == 0 || channel > 16) return;
    if (note > 127 || velocity > 127) return;
    
    // Appliquer la transposition
    int16_t transposed_note = note + global_transpose;
    if (transposed_note < 0 || transposed_note > 127) return;
    
    uint8_t status = MIDI_NOTE_OFF | (channel - 1);
    send_midi_message(status, (uint8_t)transposed_note, velocity);
    
    // Mettre à jour l'état des notes
    if (notes_state.note_count[channel - 1] > 0) {
        notes_state.note_count[channel - 1]--;
    }
#ifdef ARDUINO_ARCH_STM32
    notes_state.last_note_time[channel - 1] = HAL_GetTick();
#endif
#ifdef ARDUINO_ARCH_ESP32
    notes_state.last_note_time[channel - 1] = millis();
#endif
}

/**
 * @brief Envoie un message Control Change
 */
void hid_midi_control_change(uint8_t channel, uint8_t controller, uint8_t value) {
    if (channel == 0 || channel > 16) return;
    if (controller > 127 || value > 127) return;
    
    uint8_t status = MIDI_CONTROL_CHANGE | (channel - 1);
    send_midi_message(status, controller, value);
}

/**
 * @brief Envoie un message Pitch Bend
 */
void hid_midi_pitch_bend(uint8_t channel, uint16_t value) {
    if (channel == 0 || channel > 16) return;
    if (value > 16383) return;
    
    uint8_t status = MIDI_PITCH_BEND | (channel - 1);
    uint8_t lsb = value & 0x7F;
    uint8_t msb = (value >> 7) & 0x7F;
    send_midi_message(status, lsb, msb);
}

/**
 * @brief Convertit les valeurs CV en Control Changes MIDI
 */
void hid_midi_send_cv_as_cc(uint16_t cv1_value, uint16_t cv2_value) {
    // Conversion 12-bit DAC (0-4095) vers 7-bit MIDI (0-127)
    uint8_t cc1_value = (cv1_value * 127) / 4095;
    uint8_t cc2_value = (cv2_value * 127) / 4095;
    
    // Envoyer CV1 comme CC74 (Filter Cutoff) sur le canal CV1
    hid_midi_control_change(midi_config.cv1_channel, MIDI_CC_FILTER_CUTOFF, cc1_value);
    
    // Envoyer CV2 comme CC71 (Filter Resonance) sur le canal CV2
    hid_midi_control_change(midi_config.cv2_channel, 71, cc2_value);
}

/**
 * @brief Convertit les mouvements souris en messages MIDI
 */
void hid_midi_mouse_to_midi(int8_t offset_x, int8_t offset_y, bool button_pressed) {
    // Mise à jour cumulative des contrôleurs souris
    mouse_cc_x += offset_x / 4; // Divisé par 4 pour ralentir la progression
    mouse_cc_y += offset_y / 4;
    
    // Limitation dans la plage MIDI
    if (mouse_cc_x < 0) mouse_cc_x = 0;
    if (mouse_cc_x > 127) mouse_cc_x = 127;
    if (mouse_cc_y < 0) mouse_cc_y = 0;
    if (mouse_cc_y > 127) mouse_cc_y = 127;
    
    // Envoyer les mouvements comme Control Changes
    if (abs(offset_x) > 0) {
        hid_midi_control_change(midi_config.mouse_channel, MIDI_CC_MODULATION, mouse_cc_x);
    }
    
    if (abs(offset_y) > 0) {
        hid_midi_control_change(midi_config.mouse_channel, MIDI_CC_EXPRESSION, mouse_cc_y);
    }
    
    // Bouton de la souris comme Sustain Pedal
    static bool last_button_state = false;
    if (button_pressed != last_button_state) {
        uint8_t sustain_value = button_pressed ? 127 : 0;
        hid_midi_control_change(midi_config.mouse_channel, MIDI_CC_SUSTAIN, sustain_value);
        last_button_state = button_pressed;
    }
}

/**
 * @brief Convertit une touche ADB en note MIDI
 */
void hid_midi_keyboard_to_midi(uint8_t adb_key, bool pressed) {
    // Vérifier si la touche est dans notre mapping
    if (ADB_TO_MIDI_MAP[adb_key] == 0) {
        return; // Touche non mappée
    }
    
    uint8_t midi_note = ADB_TO_MIDI_MAP[adb_key];
    uint8_t velocity = pressed ? MIDI_VELOCITY_DEFAULT : 0;
    
    if (pressed) {
        hid_midi_note_on(midi_config.keyboard_channel, midi_note, velocity);
    } else {
        hid_midi_note_off(midi_config.keyboard_channel, midi_note, velocity);
    }
}

/**
 * @brief Configure la transposition globale
 */
void hid_midi_set_transpose(int8_t transpose_semitones) {
    if (transpose_semitones >= -12 && transpose_semitones <= 12) {
        global_transpose = transpose_semitones;
    }
}

/**
 * @brief Configure l'arpégiateur
 */
void hid_midi_set_arpeggiator(bool enabled, uint8_t tempo, uint8_t pattern) {
    arpeggiator_enabled = enabled;
    arpeggiator_tempo = tempo;
    arpeggiator_pattern = pattern;
    arp_step = 0;
}

/**
 * @brief Traite l'arpégiateur (appelé régulièrement)
 */
void hid_midi_process_arpeggiator(void) {
    if (!arpeggiator_enabled) return;
    
    uint32_t interval = (60000 / arpeggiator_tempo) / 4; // Notes en croches
    
    uint32_t current_time;
#ifdef ARDUINO_ARCH_STM32
    current_time = HAL_GetTick();
#endif
#ifdef ARDUINO_ARCH_ESP32
    current_time = millis();
#endif
    
    if (current_time - last_arp_time >= interval) {
        // Logique d'arpège simple (à développer)
        // Pour l'instant, juste un exemple avec des notes fixes
        uint8_t arp_notes[] = {60, 64, 67, 72}; // Accord de Do majeur
        uint8_t note_count = 4;
        
        if (arp_step < note_count) {
            hid_midi_note_on(midi_config.keyboard_channel, arp_notes[arp_step], MIDI_VELOCITY_DEFAULT);
            
            // Note off de la note précédente
            if (arp_step > 0) {
                hid_midi_note_off(midi_config.keyboard_channel, arp_notes[arp_step - 1], 0);
            }
            
            arp_step++;
        } else {
            arp_step = 0;
            // Note off de la dernière note
            hid_midi_note_off(midi_config.keyboard_channel, arp_notes[note_count - 1], 0);
        }
        
        last_arp_time = current_time;
    }
}

/**
 * @brief Envoie All Notes Off
 */
void hid_midi_all_notes_off(uint8_t channel) {
    if (channel == 0) {
        // Tous les canaux
        for (uint8_t ch = 1; ch <= 16; ch++) {
            hid_midi_control_change(ch, 123, 0); // All Notes Off
        }
    } else if (channel <= 16) {
        hid_midi_control_change(channel, 123, 0); // All Notes Off
    }
}

/**
 * @brief Obtient l'état des notes MIDI
 */
const midi_notes_state_t* hid_midi_get_notes_state(void) {
    return &notes_state;
}

/**
 * @brief Active/désactive le mode debug
 */
void hid_midi_set_debug(bool enabled) {
    debug_enabled = enabled;
}

/**
 * @brief Envoie un message MIDI raw
 */
void hid_midi_send_raw(uint8_t status, uint8_t data1, uint8_t data2) {
    send_midi_message(status, data1, data2);
}
