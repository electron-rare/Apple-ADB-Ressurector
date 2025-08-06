/**
 * @file hid_midi.h
 * @brief Interface HID MIDI pour clavier et souris Apple ADB
 * @part of Apple-ADB-Ressurector
 * 
 * @date 2025
 * @author Clément SAILLANT
 * @license GNU GPL v3
 */

#ifndef HID_MIDI_H
#define HID_MIDI_H

#include <stdint.h>
#include <stdbool.h>

// Configuration MIDI
#define MIDI_CHANNEL_DEFAULT 1              // Canal MIDI par défaut (1-16)
#define MIDI_NOTE_ON 0x90                   // Commande Note On
#define MIDI_NOTE_OFF 0x80                  // Commande Note Off
#define MIDI_CONTROL_CHANGE 0xB0            // Commande Control Change
#define MIDI_PITCH_BEND 0xE0                // Commande Pitch Bend
#define MIDI_VELOCITY_DEFAULT 64            // Vélocité par défaut
#define MIDI_VELOCITY_MAX 127               // Vélocité maximale

// Assignations Control Change
#define MIDI_CC_MODULATION 1                // CC1 : Roue de modulation
#define MIDI_CC_BREATH_CONTROL 2            // CC2 : Contrôleur de souffle
#define MIDI_CC_VOLUME 7                    // CC7 : Volume
#define MIDI_CC_PAN 10                      // CC10 : Pan
#define MIDI_CC_EXPRESSION 11               // CC11 : Expression
#define MIDI_CC_SUSTAIN 64                  // CC64 : Pédale de sustain
#define MIDI_CC_PORTAMENTO_TIME 5           // CC5 : Temps de portamento
#define MIDI_CC_FILTER_CUTOFF 74            // CC74 : Cutoff du filtre

// Configuration des canaux MIDI
typedef struct {
    uint8_t keyboard_channel;               // Canal pour les notes du clavier
    uint8_t mouse_channel;                  // Canal pour les contrôles souris
    uint8_t cv1_channel;                    // Canal pour les données CV1
    uint8_t cv2_channel;                    // Canal pour les données CV2
} midi_channels_config_t;

// État des notes MIDI
typedef struct {
    uint8_t active_notes[16];               // Notes actives par canal
    uint8_t note_count[16];                 // Nombre de notes par canal
    uint32_t last_note_time[16];            // Dernière activité par canal
} midi_notes_state_t;

/**
 * @brief Initialise l'interface HID MIDI
 */
void hid_midi_init(void);

/**
 * @brief Ferme l'interface HID MIDI
 */
void hid_midi_close(void);

/**
 * @brief Configure les canaux MIDI
 * @param config Configuration des canaux MIDI
 */
void hid_midi_configure_channels(const midi_channels_config_t* config);

/**
 * @brief Envoie un message Note On
 * @param channel Canal MIDI (1-16)
 * @param note Note MIDI (0-127)
 * @param velocity Vélocité (0-127)
 */
void hid_midi_note_on(uint8_t channel, uint8_t note, uint8_t velocity);

/**
 * @brief Envoie un message Note Off
 * @param channel Canal MIDI (1-16)
 * @param note Note MIDI (0-127)
 * @param velocity Vélocité de relâchement (0-127)
 */
void hid_midi_note_off(uint8_t channel, uint8_t note, uint8_t velocity);

/**
 * @brief Envoie un message Control Change
 * @param channel Canal MIDI (1-16)
 * @param controller Numéro du contrôleur (0-127)
 * @param value Valeur du contrôleur (0-127)
 */
void hid_midi_control_change(uint8_t channel, uint8_t controller, uint8_t value);

/**
 * @brief Envoie un message Pitch Bend
 * @param channel Canal MIDI (1-16)
 * @param value Valeur de pitch bend (0-16383, 8192 = centre)
 */
void hid_midi_pitch_bend(uint8_t channel, uint16_t value);

/**
 * @brief Envoie les données CV en tant que Control Changes MIDI
 * @param cv1_value Valeur CV1 (0-4095)
 * @param cv2_value Valeur CV2 (0-4095)
 */
void hid_midi_send_cv_as_cc(uint16_t cv1_value, uint16_t cv2_value);

/**
 * @brief Convertit les mouvements souris en messages MIDI
 * @param offset_x Déplacement horizontal (-127 à +127)
 * @param offset_y Déplacement vertical (-127 à +127)
 * @param button_pressed État du bouton de la souris
 */
void hid_midi_mouse_to_midi(int8_t offset_x, int8_t offset_y, bool button_pressed);

/**
 * @brief Convertit une touche ADB en note MIDI
 * @param adb_key Code de la touche ADB
 * @param pressed État de la touche (true = pressée, false = relâchée)
 */
void hid_midi_keyboard_to_midi(uint8_t adb_key, bool pressed);

/**
 * @brief Active/désactive le mode transpose
 * @param transpose_semitones Transposition en demi-tons (-12 à +12)
 */
void hid_midi_set_transpose(int8_t transpose_semitones);

/**
 * @brief Active/désactive l'arpégiateur MIDI
 * @param enabled État de l'arpégiateur
 * @param tempo Tempo en BPM (60-200)
 * @param pattern Type d'arpège (0=montant, 1=descendant, 2=ping-pong)
 */
void hid_midi_set_arpeggiator(bool enabled, uint8_t tempo, uint8_t pattern);

/**
 * @brief Traite l'arpégiateur (à appeler régulièrement)
 */
void hid_midi_process_arpeggiator(void);

/**
 * @brief Envoie un message MIDI All Notes Off
 * @param channel Canal MIDI (1-16, 0 pour tous les canaux)
 */
void hid_midi_all_notes_off(uint8_t channel);

/**
 * @brief Obtient l'état actuel des notes MIDI
 * @return Pointeur vers l'état des notes (lecture seule)
 */
const midi_notes_state_t* hid_midi_get_notes_state(void);

/**
 * @brief Active/désactive le mode débug MIDI
 * @param enabled État du mode debug
 */
void hid_midi_set_debug(bool enabled);

/**
 * @brief Envoie un message MIDI raw (3 octets)
 * @param status Byte de statut (commande + canal)
 * @param data1 Premier byte de données
 * @param data2 Deuxième byte de données
 */
void hid_midi_send_raw(uint8_t status, uint8_t data1, uint8_t data2);

#endif // HID_MIDI_H
