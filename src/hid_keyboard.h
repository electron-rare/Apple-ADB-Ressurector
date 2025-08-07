/**
 * @file hid_keyboard.h
 * @brief Gestion des fonctionnalités HID pour les claviers.
 * @part of Apple-ADB-Ressurector
 * Inspiré et basé sur le travail initial de Szymon Łopaciuk https://github.com/szymonlopaciuk/stm32-adb2usb
 * 
 * @date 2025
 * @license GNU GPL v3
 */

#ifndef HID_KEYBOARD_H
#define HID_KEYBOARD_H

#include <stdint.h>
#include <stdbool.h>
#include <stdbool.h>
#include "adb.h"

#define KEY_REPORT_KEYS_COUNT 6 /**< Nombre maximum de touches dans un rapport HID. */

// Masques pour les modificateurs HID
#define KEY_MOD_LCTRL  0x01
#define KEY_MOD_LSHIFT 0x02
#define KEY_MOD_LALT   0x04
#define KEY_MOD_LMETA  0x08
#define KEY_MOD_RCTRL  0x10
#define KEY_MOD_RSHIFT 0x20
#define KEY_MOD_RALT   0x40
#define KEY_MOD_RMETA  0x80

/**
 * @struct hid_key_report_kbd
 * @brief Structure représentant un rapport HID pour un clavier.
 */
struct hid_key_report_kbd {
    uint8_t modifiers; /**< Modificateurs actifs (Ctrl, Alt, etc.). */
    uint8_t keys[KEY_REPORT_KEYS_COUNT]; /**< Tableau des touches actives. */
};

/**
 * @brief Initialise le clavier HID.
 */
void hid_keyboard_init();

/**
 * @brief Ferme le clavier HID.
 */
void hid_keyboard_close();

/**
 * @brief Envoie un rapport HID pour le clavier.
 * 
 * @param report Pointeur vers le rapport HID à envoyer.
 */
void hid_keyboard_send_report(hid_key_report_kbd* report);

/**
 * @brief Met à jour les touches du rapport HID à partir d'un registre ADB.
 * 
 * @param report Pointeur vers le rapport HID.
 * @param reg Données du registre ADB.
 * @return true si le rapport a été modifié, false sinon.
 */
bool hid_keyboard_set_keys_from_adb_register(hid_key_report_kbd* report, adb_data<adb_kb_keypress> reg);

/**
 * @brief Met à jour une touche spécifique dans le rapport HID.
 * 
 * @param report Pointeur vers le rapport HID.
 * @param hid_keycode Code HID de la touche.
 * @param released Indique si la touche est relâchée.
 * @return true si le rapport a été modifié, false sinon.
 */
bool hid_keyboard_update_key_in_report(hid_key_report_kbd* report, uint8_t hid_keycode, bool released);

/**
 * @brief Ajoute une touche au rapport HID.
 * 
 * @param report Pointeur vers le rapport HID.
 * @param hid_keycode Code HID de la touche.
 * @return true si la touche a été ajoutée, false sinon.
 */
bool hid_keyboard_add_key_to_report(hid_key_report_kbd* report, uint8_t hid_keycode);

/**
 * @brief Supprime une touche du rapport HID.
 * 
 * @param report Pointeur vers le rapport HID.
 * @param hid_keycode Code HID de la touche.
 * @return true si la touche a été supprimée, false sinon.
 */
bool hid_keyboard_remove_key_from_report(hid_key_report_kbd* report, uint8_t hid_keycode);

/**
 * @brief Met à jour les modificateurs dans le rapport HID.
 * 
 * @param report Pointeur vers le rapport HID.
 * @param modifier Code du modificateur (ex. Shift, Ctrl).
 * @param pressed Indique si le modificateur est pressé (true) ou relâché (false).
 * @return true si le rapport a été modifié, false sinon.
 */
bool hid_keyboard_update_modifier_in_report(hid_key_report_kbd* report, uint8_t modifier, bool pressed);

#ifdef ARDUINO_ARCH_STM32
// Configuration CV pour clavier musical (partage les sorties avec la souris)
#define KEYBOARD_CV_ENABLED

// Mapping clavier vers notes (standard MIDI)
#define KEY_NOTE_C4     60      // Do central (261.63 Hz)
#define KEY_NOTE_C4_SHARP 61    // Do# 
#define KEY_NOTE_D4     62      // Ré
#define KEY_NOTE_D4_SHARP 63    // Ré#
#define KEY_NOTE_E4     64      // Mi
#define KEY_NOTE_F4     65      // Fa
#define KEY_NOTE_F4_SHARP 66    // Fa#
#define KEY_NOTE_G4     67      // Sol
#define KEY_NOTE_G4_SHARP 68    // Sol#
#define KEY_NOTE_A4     69      // La (440 Hz)
#define KEY_NOTE_A4_SHARP 70    // La#
#define KEY_NOTE_B4     71      // Si

// Fonctions CV pour clavier
/**
 * @brief Convertit un code de touche ADB en note MIDI avec canal CV
 * @param adb_key Code de touche ADB
 * @param cv_channel Pointeur vers le canal CV de sortie (1=CV1, 2=CV2)
 * @return Note MIDI (0-127) ou 255 si pas de correspondance
 */
uint8_t hid_keyboard_adb_to_midi_note(uint8_t adb_key, uint8_t* cv_channel = nullptr);

/**
 * @brief Convertit une note MIDI en valeur CV DAC
 * @param midi_note Note MIDI (0-127)
 * @return Valeur DAC 12-bit (0-4095)
 */
uint16_t hid_keyboard_midi_note_to_cv(uint8_t midi_note);

/**
 * @brief Traite les touches pour la sortie CV musicale
 * @param report Rapport HID du clavier
 */
void hid_keyboard_process_cv_output(hid_key_report_kbd* report);

#endif

#endif // HID_KEYBOARD_H