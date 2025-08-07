/**
 * @file hid_structures.h
 * @brief Structures HID pour STM32H7A3
 * 
 * Définitions des structures de données HID communes
 * pour clavier et souris, adaptées au STM32H7A3
 */

#ifndef HID_STRUCTURES_H
#define HID_STRUCTURES_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @struct hid_key_report
 * @brief Structure du rapport clavier HID
 */
typedef struct {
    uint8_t modifiers;    /**< Modificateurs (Ctrl, Alt, Shift, etc.) */
    uint8_t reserved;     /**< Octet réservé */
    uint8_t keys[6];      /**< Tableau des touches pressées */
} hid_key_report;

/**
 * @struct hid_mouse_report
 * @brief Structure du rapport souris HID
 */
typedef struct {
    uint8_t buttons;      /**< État des boutons de la souris */
    int8_t x;             /**< Déplacement relatif X */
    int8_t y;             /**< Déplacement relatif Y */
    int8_t wheel;         /**< Déplacement de la roulette */
} hid_mouse_report;

/**
 * @brief Données ADB souris (compatibilité F303)
 */
typedef struct {
    uint16_t raw;
    struct {
        uint8_t button_pressed : 1;
        int8_t x_offset : 7;
        int8_t y_offset;
    } data;
} adb_mouse_data_t;

/**
 * @brief Données ADB clavier (compatibilité F303)
 */
typedef struct {
    uint32_t raw;
    struct {
        uint8_t key0;
        uint8_t released0 : 1;
        uint8_t key1 : 7;
        uint8_t released1 : 1;
        uint16_t unused : 15;
    } data;
} adb_key_data_t;

/**
 * @brief Wrapper compatible avec F303
 */
static inline bool adb_mouse_data_has_value(const adb_mouse_data_t* mouse_data) {
    return mouse_data->raw != 0;
}

static inline bool adb_key_data_has_value(const adb_key_data_t* key_data) {
    return key_data->raw != 0;
}

#ifdef __cplusplus
}
#endif

#endif // HID_STRUCTURES_H
