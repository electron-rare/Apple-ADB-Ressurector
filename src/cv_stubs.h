/**
 * @file cv_stubs.h
 * @brief Headers pour les stubs CV/DAC STM32H7
 */

#ifndef CV_STUBS_H
#define CV_STUBS_H

#include <Arduino.h>
#include <stdint.h>
#include <stdbool.h>

// Forward declaration avec nom standard
struct hid_key_report {
    uint8_t modifier;
    uint8_t reserved;
    uint8_t keycode[6];
};

// Fonctions C pour compatibilité F303
extern "C" {
    // Fonctions DAC/CV de base
    void dac_cv_update_cumulative(int8_t mouse_x, int8_t mouse_y);
    void cv_modulation_update_fm(int8_t mouse_x, int8_t mouse_y);
    void dac_cv_reset_values(void);
    uint16_t dac_cv_get_cv1_value(void);
    uint16_t dac_cv_get_cv2_value(void);
    void dac_cv_set_gate(bool state);
    void dac_cv_update_fm_modulation(int8_t offset_x, int8_t offset_y);
    
    // Gestionnaire DAC/CV
    void dac_cv_manager_init(void);
    void dac_cv_manager_deinit(void);
    void dac_cv_write_direct(uint8_t channel, uint16_t value);
    void dac_cv_set_gate(bool state);
    void dac_cv_reset_values(void);
    void cv_modulation_init(void);
    void cv_modulation_process(void);
    
    // Fonctions F303 avancées
    void dac_cv_manager_init(void);
    void dac_cv_manager_deinit(void);
    void dac_cv_start_portamento(uint8_t cv_channel, uint16_t target_cv);
    void dac_cv_update_fm_modulation(int8_t mouse_x, int8_t mouse_y);
    void cv_modulation_start_portamento(uint8_t cv_channel, uint16_t target_cv);
    void cv_modulation_set_vibrato(bool enabled);
    void cv_modulation_set_vibrato_params(float frequency, uint16_t depth);
    void cv_modulation_configure_vibrato(bool enabled, float frequency, uint16_t depth);
    void cv_modulation_configure_portamento_speed(float speed);
    void cv_modulation_reset_cv_values(void);
    void cv_modulation_set_fm_debug(bool enabled);
    void cv_modulation_debug_performance_stats(void);
    void cv_modulation_debug_fm_report(void);
    void cv_modulation_test_fm(uint32_t test_duration);
}

// Classes STM32H7
class CVModulation {
public:
    void begin();
    void process_modulations();
    void print_performance_stats();
    void print_debug_info();
    void reset_performance_counters();
    void start_portamento(uint8_t channel, uint16_t target);
    void configure_vibrato(bool enabled, float freq, uint16_t depth);
    void update_fm_modulation(int8_t mouse_x, int8_t mouse_y);
    void set_portamento_speed(float speed);
};

class DACCVManager {
public:
    void begin();
    void reset_cv_values();
    void update_led_feedback(uint8_t led_mask);
    void init_dac_system();
    void deinit_dac_system();
    void write_cv_direct(uint32_t channel, uint16_t value);
    void set_gate_output(bool state);
    void update_cumulative_cv(int8_t offset_x, int8_t offset_y);
    void start_portamento_transition(uint8_t cv_channel, uint16_t target_cv);
};

// Type pour compatibilité HID
typedef struct {
    uint8_t modifier;
    uint8_t reserved;
    uint8_t keycode[6];
} hid_key_report;

typedef struct {
    uint8_t buttons;
    int8_t x;
    int8_t y;
    int8_t wheel;
} hid_mouse_report;

// Stubs pour ADB STM32H7
namespace ADBStubs {
    bool adb_listen_stub(uint8_t address, uint8_t handler_id);
    uint16_t adb_read_register_stub(uint8_t address, uint8_t reg);
}

// Stubs pour HID STM32H7  
namespace HIDStubs {
    void hid_composite_deinit_stub();
    void usbd_hid_keyboard_send_report_stub(uint8_t* report, uint8_t size);
}

// Forward declaration pour MIDI STM32H7
class HIDMidi;
extern HIDMidi midi;

// Stubs MIDI STM32H7
namespace MIDIStubs {
    void midi_init_stub();
    void midi_send_note_stub(uint8_t channel, uint8_t note, uint8_t velocity);
    void midi_send_cc_stub(uint8_t channel, uint8_t controller, uint8_t value);
}

#endif // CV_STUBS_H
