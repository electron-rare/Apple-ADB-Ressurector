/**
 * @file hid_mouse.cpp
 * @brief Implémentation des fonctionnalités HID pour les souris.
 * @part of Apple-ADB-Ressurector
 * Inspiré et basé sur le travail initial de Szymon Łopaciuk https://github.com/szymonlopaciuk/stm32-adb2usb
 * 
 * 
 * @date 2025
 * @author Clément SAILLANT
 * Dépôt actuel : https://github.com/electron-rare/Apple-ADB-Ressurector
 * @license GNU GPL v3
 */

#include "hid_mouse.h"

#ifdef ARDUINO_ARCH_STM32
#include "usbd_hid_composite_if.h"
#include "dac_cv_manager.h"
#endif

#include <Arduino.h>

#ifdef ARDUINO_ARCH_ESP32
#include <BLEHIDDevice.h> // Ajout de l'inclusion manquante pour BLECharacteristic
#include "ADBKeymap.h" // Assurez-vous que la conversion ADB vers HID est incluse
extern BLECharacteristic* input_mouse; // Déclaration externe pour input_mouse
extern bool isBleConnected; // Déclaration externe pour isBleConnected
#endif

#ifdef ARDUINO_ARCH_STM32
/**
 * @brief Initialise le DAC pour les sorties CV (supprimé - maintenant dans dac_cv_manager)
 */
#endif

#ifdef ARDUINO_ARCH_STM32
/**
 * @brief Écrit une valeur sur le DAC (supprimé - maintenant dans dac_cv_manager)
 */
#endif

/**
 * @brief Remet les valeurs CV au centre (redirect vers dac_cv_manager).
 */
void hid_mouse_reset_cv_values(void) {
#ifdef ARDUINO_ARCH_STM32
    dac_cv_reset_values();
#endif
}

/**
 * @brief Obtient la valeur CV1 actuelle (redirect vers dac_cv_manager).
 * @return Valeur DAC actuelle pour CV1 (0-4095)
 */
uint16_t hid_mouse_get_cv1_value(void) {
#ifdef ARDUINO_ARCH_STM32
    return dac_cv_get_cv1_value();
#else
    return 0;
#endif
}

/**
 * @brief Obtient la valeur CV2 actuelle (redirect vers dac_cv_manager).
 * @return Valeur DAC actuelle pour CV2 (0-4095)
 */
uint16_t hid_mouse_get_cv2_value(void) {
#ifdef ARDUINO_ARCH_STM32
    return dac_cv_get_cv2_value();
#else
    return 0;
#endif
}

/**
 * @brief Initialise la souris HID.
 */
void hid_mouse_init() {
#ifdef ARDUINO_ARCH_STM32
    Serial.println("Initialisation de la souris HID USB...");
    HID_Composite_Init(HID_MOUSE);
    
    // Initialisation du gestionnaire DAC/CV centralisé
    dac_cv_manager_init();
    
    Serial.println("Souris HID USB et gestionnaire DAC/CV initialisés.");
#endif

#ifdef ARDUINO_ARCH_ESP32
    Serial.println("Initialisation de la souris HID Bluetooth...");
    // L'initialisation Bluetooth HID est déjà gérée dans `setupBluetoothHID` dans main.cpp
    Serial.println("Souris HID Bluetooth initialisée.");
#endif
}

/**
 * @brief Ferme la souris HID.
 */
void hid_mouse_close() {
#ifdef ARDUINO_ARCH_STM32
    Serial.println("Fermeture de la souris HID USB...");
    
    // Fermeture du gestionnaire DAC/CV
    dac_cv_manager_deinit();
    
    HID_Composite_DeInit(HID_MOUSE);
    Serial.println("Souris HID USB fermée.");
#endif

#ifdef ARDUINO_ARCH_ESP32
    Serial.println("Fermeture de la souris HID Bluetooth...");
    // Aucune action spécifique nécessaire pour ESP32, car Bluetooth HID est géré globalement.
    Serial.println("Souris HID Bluetooth fermée.");
#endif
}

/**
 * @brief Envoie un rapport HID pour la souris.
 * 
 * @param button État du bouton de la souris (appuyé ou relâché).
 * @param offset_x Déplacement horizontal de la souris.
 * @param offset_y Déplacement vertical de la souris.
 */
void hid_mouse_send_report(bool button, int8_t offset_x, int8_t offset_y) {
    uint8_t m[4];
    m[0] = button; // Bouton de la souris (0 = relâché, 1 = appuyé)
    m[1] = offset_x; // Déplacement horizontal
    m[2] = offset_y; // Déplacement vertical
    m[3] = 0; // Réservé

    // Fonction CV / GATE souris avec gestionnaire DAC centralisé
#ifdef ARDUINO_ARCH_STM32
    // Mise à jour des valeurs CV via le gestionnaire centralisé
    dac_cv_update_cumulative(offset_x, offset_y);
    
    // Contrôle du signal GATE via le gestionnaire centralisé
    dac_cv_set_gate(button);
    
    // Mise à jour de la modulation FM basée sur les mouvements souris
    dac_cv_update_fm_modulation(offset_x, offset_y);
#endif

    Serial.print("Envoi du rapport HID souris - Bouton: ");
    Serial.print(button);
    Serial.print(", X: ");
    Serial.print(offset_x);
    Serial.print(", Y: ");
    Serial.println(offset_y);
    
#ifdef ARDUINO_ARCH_STM32
    // Obtention des valeurs actuelles pour debug
    uint16_t cv1_val = dac_cv_get_cv1_value();
    uint16_t cv2_val = dac_cv_get_cv2_value();
    
    Serial.print("CV1 cumulé (X): ");
    Serial.print(cv1_val);
    Serial.print(" (");
    Serial.print((float)(cv1_val * 3.3 / 4095.0), 2);
    Serial.print("V), CV2 cumulé (Y): ");
    Serial.print(cv2_val);
    Serial.print(" (");
    Serial.print((float)(cv2_val * 3.3 / 4095.0), 2);
    Serial.println("V)");
#endif

#ifdef ARDUINO_ARCH_STM32
    HID_Composite_mouse_sendReport(m, 4);
#endif

#ifdef ARDUINO_ARCH_ESP32
    if (isBleConnected) {
        // Traduction des données ADB en HID Bluetooth
        uint8_t bt_report[4] = {m[0], m[1], m[2], m[3]};

        // Envoi du rapport via Bluetooth
        input_mouse->setValue(bt_report, sizeof(bt_report));
        input_mouse->notify();

        // Libération des boutons entre deux actions pour éviter les répétitions
        delay(5);
        bt_report[0] = 0; // Aucun bouton appuyé
        input_mouse->setValue(bt_report, sizeof(bt_report));
        input_mouse->notify();
    }
#endif
}