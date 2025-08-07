/**
 * @file adb_utilities.cpp
 * @brief Implémentation des utilitaires ADB pour STM32H7A3
 */

#include "adb_utilities.h"
#include <ADB.h>

/**
 * @brief Configure les touches du rapport HID à partir du registre ADB
 */
bool hid_keyboard_set_keys_from_adb_register(hid_key_report* key_report, const adb_key_data_t* key_data) {
    if (!key_report || !key_data) {
        return false;
    }
    
    bool changed = false;
    
    // Effacer le rapport existant
    hid_keyboard_clear_report(key_report);
    
    // Traitement de la première touche
    if (key_data->data.key0 != 0) {
        if (!key_data->data.released0) {
            // Touche pressée
            key_report->keys[0] = key_data->data.key0;
            changed = true;
        }
    }
    
    // Traitement de la deuxième touche
    if (key_data->data.key1 != 0) {
        if (!key_data->data.released1) {
            // Touche pressée
            key_report->keys[1] = key_data->data.key1;
            changed = true;
        }
    }
    
    return changed;
}
