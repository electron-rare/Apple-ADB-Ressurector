/**
 * @file hid_mouse.h
 * @brief Gestion des fonctionnalités HID pour les souris.
 * @part of Apple-ADB-Ressurector
 * Inspiré et basé sur le travail initial de Szymon Łopaciuk https://github.com/szymonlopaciuk/stm32-adb2usb
 * AaaaAaAa
 * 
 * @date 2025
 * @author Clément SAILLANT
 * Dépôt actuel : https://github.com/electron-rare/Apple-ADB-Ressurector
 * @license GNU GPL v3
 */

#ifndef HID_MOUSE_h
#define HID_MOUSE_h

#include <stdint.h>
#include <stdbool.h>

/**
 * @brief Initialise la souris HID (DAC géré par dac_cv_manager).
 */
void hid_mouse_init();

/**
 * @brief Ferme la souris HID.
 */
void hid_mouse_close();

/**
 * @brief Envoie un rapport HID pour la souris.
 * 
 * @param button État du bouton de la souris (appuyé ou relâché).
 * @param offset_x Déplacement horizontal de la souris.
 * @param offset_y Déplacement vertical de la souris.
 */
void hid_mouse_send_report(bool button, int8_t offset_x, int8_t offset_y);

#ifdef ARDUINO_ARCH_STM32
/**
 * @brief Remet les valeurs CV au centre (compatibilité - redirect vers dac_cv_manager).
 */
void hid_mouse_reset_cv_values(void);

/**
 * @brief Obtient la valeur CV1 actuelle (compatibilité - redirect vers dac_cv_manager).
 * @return Valeur DAC actuelle pour CV1 (0-4095)
 */
uint16_t hid_mouse_get_cv1_value(void);

/**
 * @brief Obtient la valeur CV2 actuelle (compatibilité - redirect vers dac_cv_manager).
 * @return Valeur DAC actuelle pour CV2 (0-4095)
 */
uint16_t hid_mouse_get_cv2_value(void);
#endif

#endif