/**
 * @file hid_midi.h
 * @brief Interface HID MIDI pour clavier et souris Apple ADB - Version H7A3
 * @part of Apple-ADB-Ressurector H7A3 Enhanced
 * 
 * Fonctionnalités MIDI complètes adaptées pour STM32H7A3 haute performance
 * 
 * @date 2025
 * @author Clément SAILLANT, adaptations H7A3 par Electron_Rare
 * @license GNU GPL v3
 */

#ifndef HID_MIDI_H
#define HID_MIDI_H

#include <Arduino.h>

// Configuration MIDI H7A3
#define MIDI_CHANNEL_DEFAULT 1              // Canal MIDI par défaut (1-16)
#define MIDI_NOTE_ON 0x90                   // Commande Note On
#define MIDI_NOTE_OFF 0x80                  // Commande Note Off
#define MIDI_CONTROL_CHANGE 0xB0            // Commande Control Change
#define MIDI_PITCH_BEND 0xE0                // Commande Pitch Bend
#define MIDI_VELOCITY_DEFAULT 64            // Vélocité par défaut
#define MIDI_VELOCITY_MAX 127               // Vélocité maximale

// Assignations Control Change étendues H7A3
#define MIDI_CC_MODULATION 1                // CC1 : Roue de modulation
#define MIDI_CC_BREATH_CONTROL 2            // CC2 : Contrôleur de souffle
#define MIDI_CC_VOLUME 7                    // CC7 : Volume
#define MIDI_CC_PAN 10                      // CC10 : Pan
#define MIDI_CC_EXPRESSION 11               // CC11 : Expression
#define MIDI_CC_SUSTAIN 64                  // CC64 : Pédale de sustain
#define MIDI_CC_PORTAMENTO_TIME 5           // CC5 : Temps de portamento
#define MIDI_CC_FILTER_CUTOFF 74            // CC74 : Cutoff du filtre
#define MIDI_CC_CV1_CONTROL 80              // CC80 : Contrôle CV1 (H7A3)
#define MIDI_CC_CV2_CONTROL 81              // CC81 : Contrôle CV2 (H7A3)
#define MIDI_CC_GATE_CONTROL 82             // CC82 : Contrôle GATE (H7A3)

// Configuration des canaux MIDI H7A3
typedef struct {
    uint8_t keyboard_channel;               // Canal pour les notes du clavier
    uint8_t mouse_channel;                  // Canal pour les contrôles souris
    uint8_t cv1_channel;                    // Canal pour les données CV1
    uint8_t cv2_channel;                    // Canal pour les données CV2
    uint8_t gate_channel;                   // Canal pour le signal GATE
} midi_channels_config_t;

// État des notes MIDI H7A3
typedef struct {
    uint8_t active_notes[16];               // Notes actives par canal
    uint8_t note_count[16];                 // Nombre de notes par canal
    uint32_t last_note_time[16];            // Dernière activité par canal
    uint32_t performance_counter;           // Compteur de performance H7A3
} midi_notes_state_t;

// Classe principale MIDI H7A3
class HIDMidiH7A3 {
public:
    void init();
    void close();
    
    // Fonctions notes
    void send_note_on(uint8_t channel, uint8_t note, uint8_t velocity);
    void send_note_off(uint8_t channel, uint8_t note, uint8_t velocity);
    void send_all_notes_off(uint8_t channel);
    
    // Fonctions control change
    void send_control_change(uint8_t channel, uint8_t controller, uint8_t value);
    void send_pitch_bend(uint8_t channel, uint16_t bend_value);
    
    // Fonctions CV/GATE spécifiques H7A3
    void send_cv1_control(uint8_t value);
    void send_cv2_control(uint8_t value);
    void send_gate_control(bool state);
    
    // Configuration H7A3
    void configure_channels(midi_channels_config_t* config);
    void set_velocity_curve(float curve);
    void enable_performance_mode(bool enabled);
    
    // Debug et monitoring H7A3
    void print_performance_stats();
    void print_channel_activity();
    void reset_performance_counters();
    
private:
    midi_channels_config_t channels;
    midi_notes_state_t state;
    float velocity_curve;
    bool performance_mode;
    uint32_t message_count;
};

// Fonctions globales pour compatibilité F303
extern "C" {
    void hid_midi_init(void);
    void hid_midi_close(void);
    void hid_midi_send_note_on(uint8_t channel, uint8_t note, uint8_t velocity);
    void hid_midi_send_note_off(uint8_t channel, uint8_t note, uint8_t velocity);
    void hid_midi_send_control_change(uint8_t channel, uint8_t controller, uint8_t value);
    void hid_midi_send_pitch_bend(uint8_t channel, uint16_t bend_value);
    void hid_midi_process_keyboard(uint8_t* keys, uint8_t key_count);
    void hid_midi_process_mouse(int8_t delta_x, int8_t delta_y, uint8_t buttons);
    void hid_midi_configure_channels(uint8_t kbd_ch, uint8_t mouse_ch, uint8_t cv1_ch, uint8_t cv2_ch);
    void hid_midi_set_velocity_curve(float curve);
    void hid_midi_debug_performance(void);
}

#endif // HID_MIDI_H
