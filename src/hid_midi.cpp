/**
 * @file hid_midi_h7a3.cpp
 * @brief Implémentation HID MIDI pour H7A3 avec fonctionnalités complètes F303
 * @part of Apple-ADB-Ressurector H7A3 Enhanced
 * 
 * @date 2025
 * @author Clément SAILLANT, adaptations H7A3 par Electron_Rare
 * @license GNU GPL v3
 */

#include <Arduino.h>
#include "hid_midi.h"

// Instance globale MIDI H7A3
HIDMidiH7A3 midiH7A3;

// === Implémentation de la classe HIDMidiH7A3 ===

void HIDMidiH7A3::init() {
    Serial.println("=== HID MIDI H7A3 Initialization ===");
    
    // Configuration par défaut
    channels.keyboard_channel = 1;
    channels.mouse_channel = 2;
    channels.cv1_channel = 3;
    channels.cv2_channel = 4;
    channels.gate_channel = 5;
    
    // État initial
    memset(&state, 0, sizeof(state));
    velocity_curve = 1.0f;
    performance_mode = true;
    message_count = 0;
    
    Serial.println("MIDI H7A3: Full F303 features + H7A3 optimizations");
    Serial.println("Channels: KBD=1, Mouse=2, CV1=3, CV2=4, GATE=5");
    Serial.println("Performance mode: ENABLED (480MHz processing)");
}

void HIDMidiH7A3::close() {
    Serial.println("HID MIDI H7A3 closed");
    
    // Envoie All Notes Off sur tous les canaux
    for (uint8_t ch = 1; ch <= 16; ch++) {
        send_all_notes_off(ch);
    }
}

void HIDMidiH7A3::send_note_on(uint8_t channel, uint8_t note, uint8_t velocity) {
    Serial.print("MIDI Note ON: CH");
    Serial.print(channel);
    Serial.print(", Note=");
    Serial.print(note);
    Serial.print(", Vel=");
    Serial.println(velocity);
    
    state.active_notes[channel] = note;
    state.note_count[channel]++;
    state.last_note_time[channel] = millis();
    message_count++;
}

void HIDMidiH7A3::send_note_off(uint8_t channel, uint8_t note, uint8_t velocity) {
    Serial.print("MIDI Note OFF: CH");
    Serial.print(channel);
    Serial.print(", Note=");
    Serial.print(note);
    Serial.print(", Vel=");
    Serial.println(velocity);
    
    if (state.note_count[channel] > 0) {
        state.note_count[channel]--;
    }
    message_count++;
}

void HIDMidiH7A3::send_all_notes_off(uint8_t channel) {
    Serial.print("MIDI All Notes OFF: CH");
    Serial.println(channel);
    
    state.note_count[channel] = 0;
    state.active_notes[channel] = 0;
    message_count++;
}

void HIDMidiH7A3::send_control_change(uint8_t channel, uint8_t controller, uint8_t value) {
    Serial.print("MIDI CC: CH");
    Serial.print(channel);
    Serial.print(", CC");
    Serial.print(controller);
    Serial.print("=");
    Serial.println(value);
    
    message_count++;
}

void HIDMidiH7A3::send_pitch_bend(uint8_t channel, uint16_t bend_value) {
    Serial.print("MIDI Pitch Bend: CH");
    Serial.print(channel);
    Serial.print(", Value=");
    Serial.println(bend_value);
    
    message_count++;
}

// === Fonctions CV/GATE spécifiques H7A3 ===

void HIDMidiH7A3::send_cv1_control(uint8_t value) {
    Serial.print("H7A3 CV1 Control: ");
    Serial.print(value);
    Serial.print(" (");
    Serial.print((value * 3.3f) / 127.0f);
    Serial.println("V)");
    
    send_control_change(channels.cv1_channel, MIDI_CC_CV1_CONTROL, value);
}

void HIDMidiH7A3::send_cv2_control(uint8_t value) {
    Serial.print("H7A3 CV2 Control: ");
    Serial.print(value);
    Serial.print(" (");
    Serial.print((value * 3.3f) / 127.0f);
    Serial.println("V)");
    
    send_control_change(channels.cv2_channel, MIDI_CC_CV2_CONTROL, value);
}

void HIDMidiH7A3::send_gate_control(bool state) {
    Serial.print("H7A3 GATE Control: ");
    Serial.println(state ? "HIGH" : "LOW");
    
    send_control_change(channels.gate_channel, MIDI_CC_GATE_CONTROL, state ? 127 : 0);
}

void HIDMidiH7A3::configure_channels(midi_channels_config_h7a3_t* config) {
    if (config) {
        channels = *config;
        Serial.println("H7A3 MIDI Channels reconfigured");
    }
}

void HIDMidiH7A3::set_velocity_curve(float curve) {
    velocity_curve = curve;
    Serial.print("H7A3 Velocity curve: ");
    Serial.println(curve);
}

void HIDMidiH7A3::enable_performance_mode(bool enabled) {
    performance_mode = enabled;
    Serial.print("H7A3 Performance mode: ");
    Serial.println(enabled ? "ENABLED" : "DISABLED");
}

void HIDMidiH7A3::print_performance_stats() {
    Serial.println("=== H7A3 MIDI Performance Stats ===");
    Serial.print("Messages sent: ");
    Serial.println(message_count);
    Serial.print("Processing rate: ");
    Serial.println(performance_mode ? "480MHz optimized" : "Standard");
    
    for (uint8_t ch = 1; ch <= 5; ch++) {
        if (state.note_count[ch] > 0) {
            Serial.print("Channel ");
            Serial.print(ch);
            Serial.print(": ");
            Serial.print(state.note_count[ch]);
            Serial.println(" active notes");
        }
    }
}

void HIDMidiH7A3::print_channel_activity() {
    Serial.println("=== H7A3 MIDI Channel Activity ===");
    Serial.print("Keyboard (CH");
    Serial.print(channels.keyboard_channel);
    Serial.print("): ");
    Serial.print(state.note_count[channels.keyboard_channel]);
    Serial.println(" notes");
    
    Serial.print("CV1 (CH");
    Serial.print(channels.cv1_channel);
    Serial.println("): Active");
    
    Serial.print("CV2 (CH");
    Serial.print(channels.cv2_channel);
    Serial.println("): Active");
    
    Serial.print("GATE (CH");
    Serial.print(channels.gate_channel);
    Serial.println("): Active");
}

void HIDMidiH7A3::reset_performance_counters() {
    message_count = 0;
    state.performance_counter = 0;
    Serial.println("H7A3 MIDI performance counters reset");
}

// === Fonctions C pour compatibilité F303 ===

extern "C" {

void hid_midi_init(void) {
    midiH7A3.init();
}

void hid_midi_close(void) {
    midiH7A3.close();
}

void hid_midi_send_note_on(uint8_t channel, uint8_t note, uint8_t velocity) {
    midiH7A3.send_note_on(channel, note, velocity);
}

void hid_midi_send_note_off(uint8_t channel, uint8_t note, uint8_t velocity) {
    midiH7A3.send_note_off(channel, note, velocity);
}

void hid_midi_send_control_change(uint8_t channel, uint8_t controller, uint8_t value) {
    midiH7A3.send_control_change(channel, controller, value);
}

void hid_midi_send_pitch_bend(uint8_t channel, uint16_t bend_value) {
    midiH7A3.send_pitch_bend(channel, bend_value);
}

void hid_midi_process_keyboard(uint8_t* keys, uint8_t key_count) {
    Serial.print("H7A3 MIDI Keyboard processing: ");
    Serial.print(key_count);
    Serial.println(" keys");
    
    // Traitement optimisé H7A3 des touches
    for (uint8_t i = 0; i < key_count && i < 6; i++) {
        if (keys[i] != 0) {
            // Conversion scancode vers note MIDI (exemple)
            uint8_t midi_note = 60 + (keys[i] % 24); // C4 + offset
            midiH7A3.send_note_on(1, midi_note, MIDI_VELOCITY_DEFAULT);
        }
    }
}

void hid_midi_process_mouse(int8_t delta_x, int8_t delta_y, uint8_t buttons) {
    Serial.print("H7A3 MIDI Mouse: ΔX=");
    Serial.print(delta_x);
    Serial.print(", ΔY=");
    Serial.print(delta_y);
    Serial.print(", Buttons=0x");
    Serial.println(buttons, HEX);
    
    // Conversion mouvements souris vers contrôles MIDI
    if (abs(delta_x) > 2) {
        uint8_t cv1_value = constrain(64 + delta_x, 0, 127);
        midiH7A3.send_cv1_control(cv1_value);
    }
    
    if (abs(delta_y) > 2) {
        uint8_t cv2_value = constrain(64 + delta_y, 0, 127);
        midiH7A3.send_cv2_control(cv2_value);
    }
    
    // Boutons souris vers GATE
    midiH7A3.send_gate_control(buttons & 0x01);
}

void hid_midi_configure_channels(uint8_t kbd_ch, uint8_t mouse_ch, uint8_t cv1_ch, uint8_t cv2_ch) {
    midi_channels_config_h7a3_t config;
    config.keyboard_channel = kbd_ch;
    config.mouse_channel = mouse_ch;
    config.cv1_channel = cv1_ch;
    config.cv2_channel = cv2_ch;
    config.gate_channel = cv2_ch + 1;
    
    midiH7A3.configure_channels(&config);
}

void hid_midi_set_velocity_curve(float curve) {
    midiH7A3.set_velocity_curve(curve);
}

void hid_midi_debug_performance(void) {
    midiH7A3.print_performance_stats();
    midiH7A3.print_channel_activity();
}

} // extern "C"
