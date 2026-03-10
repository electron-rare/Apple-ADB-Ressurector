/**
 * @file main.cpp
 * @brief Main file for the Apple ADB Ressurector project.

 * Inspiré et basé sur le travail initial de Szymon Łopaciuk
 https://github.com/szymonlopaciuk/stm32-adb2usb
 * @credits Szymon Łopaciuk
 * @author Clément SAILLANT
 * @date 2025
 * Dépôt actuel : https://github.com/electron-rare/Apple-ADB-Ressurector
 * @license GNU GPL v3
 *
 * Fonctionnalités CV/GATE pour STM32F3 :
 * - Mouvement souris X/Y : Contrôle des valeurs CV1/CV2 (accumulation)
 * - Bouton souris : Contrôle du signal GATE (ON/OFF)
 * - Reset automatique des CV après 2 secondes d'inactivité souris
 * - Modulation continue : portamento, vibrato, et modulation FM
 */

#ifndef UNIT_TEST

#include "hid_keyboard.h"
#include "hid_mouse.h"
#include <ADB.h>

#ifdef ARDUINO_ARCH_STM32
#include "dac_cv_manager.h" // Gestionnaire centralisé DAC/CV/GATE
#include "cv_modulation.h"  // Fonctions de modulation CV avancée
#endif

#define POLL_DELAY 1
// Définition de la pin ADB selon la plateforme
#ifdef ARDUINO_ARCH_ESP32
#define ADB_PIN 2
#endif
#ifdef ARDUINO_ARCH_STM32
#define ADB_PIN PB4
#endif

// Définition de la pin LED selon la plateforme
#ifdef ARDUINO_ARCH_ESP32
#define LED_PIN 4 // Pin pour ESP32 (Devkit Wemos)
#endif
#ifdef ARDUINO_ARCH_STM32
#define LED_PIN PC13 // Pin pour STM32
#endif

/**
 * @struct DeviceState
 * @brief Structure pour regrouper les états des périphériques.
 */
struct DeviceState {
  bool apple_extended_detected =
      false;                     /**< Détection du clavier Apple étendu. */
  bool keyboard_present = false; /**< Présence d'un clavier. */
  bool mouse_present = false;    /**< Présence d'une souris. */
  bool led_num = true;     /**< État de la LED Num Lock (actif par défaut). */
  bool led_caps = false;   /**< État de la LED Caps Lock. */
  bool led_scroll = false; /**< État de la LED Scroll Lock. */
  bool led_power = false;  /**< État de la LED Power. */
};

// Instances globales
ADB adb(ADB_PIN);               /**< Instance du bus ADB. */
ADBDevices adbDevices(adb);     /**< Gestionnaire des périphériques ADB. */
DeviceState deviceState;        /**< État des périphériques. */
bool caps_lock_pressed = false; /**< État de la touche Caps Lock. */

#ifdef ARDUINO_ARCH_STM32
// Variables pour le contrôle CV par la souris
unsigned long last_mouse_activity = 0; /**< Timestamp de la dernière activité souris. */
const unsigned long CV_RESET_TIMEOUT = 20000; /**< Timeout pour réinitialiser les CV (ms). */
#endif

#ifdef ARDUINO_ARCH_ESP32
#include <BLEDevice.h>
#include <BLEHIDDevice.h>
#include <HIDKeyboardTypes.h>
#include <HIDTypes.h>

// Déclaration de la structure InputReport
struct InputReport {
  uint8_t modifiers;      // bitmask: CTRL = 1, SHIFT = 2, ALT = 4
  uint8_t reserved;       // doit être 0
  uint8_t pressedKeys[6]; // jusqu'à six touches pressées simultanément
};

// The report map describes the HID device (a keyboard in this case) and
// the messages (reports in HID terms) sent and received.
static const uint8_t REPORT_MAP[] = {
    USAGE_PAGE(1),
    0x01, // Generic Desktop Controls
    USAGE(1),
    0x06, // Keyboard
    COLLECTION(1),
    0x01, // Application
    REPORT_ID(1),
    0x01, //   Report ID (1)
    USAGE_PAGE(1),
    0x07, //   Keyboard/Keypad
    USAGE_MINIMUM(1),
    0xE0, //   Keyboard Left Control
    USAGE_MAXIMUM(1),
    0xE7, //   Keyboard Right Control
    LOGICAL_MINIMUM(1),
    0x00, //   Each bit is either 0 or 1
    LOGICAL_MAXIMUM(1),
    0x01,
    REPORT_COUNT(1),
    0x08, //   8 bits for the modifier keys
    REPORT_SIZE(1),
    0x01,
    HIDINPUT(1),
    0x02, //   Data, Var, Abs
    REPORT_COUNT(1),
    0x01, //   1 byte (unused)
    REPORT_SIZE(1),
    0x08,
    HIDINPUT(1),
    0x01, //   Const, Array, Abs
    REPORT_COUNT(1),
    0x06, //   6 bytes (for up to 6 concurrently pressed keys)
    REPORT_SIZE(1),
    0x08,
    LOGICAL_MINIMUM(1),
    0x00,
    LOGICAL_MAXIMUM(1),
    0x65, //   101 keys
    USAGE_MINIMUM(1),
    0x00,
    USAGE_MAXIMUM(1),
    0x65,
    HIDINPUT(1),
    0x00, //   Data, Array, Abs
    REPORT_COUNT(1),
    0x05, //   5 bits (Num lock, Caps lock, Scroll lock, Compose, Kana)
    REPORT_SIZE(1),
    0x01,
    USAGE_PAGE(1),
    0x08, //   LEDs
    USAGE_MINIMUM(1),
    0x01, //   Num Lock
    USAGE_MAXIMUM(1),
    0x05, //   Kana
    LOGICAL_MINIMUM(1),
    0x00,
    LOGICAL_MAXIMUM(1),
    0x01,
    HIDOUTPUT(1),
    0x02, //   Data, Var, Abs
    REPORT_COUNT(1),
    0x01, //   3 bits (Padding)
    REPORT_SIZE(1),
    0x03,
    HIDOUTPUT(1),
    0x01,             //   Const, Array, Abs
    END_COLLECTION(0) // End application collection
};

// Déclarations HID Bluetooth
BLEHIDDevice *hid;
BLECharacteristic *input_keyboard;
BLECharacteristic *input_mouse;
BLECharacteristic *output_keyboard;
bool isBleConnected = false;

const InputReport NO_KEY_PRESSED = {};

// Callbacks pour la connexion BLE
class BleHIDCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer *server) {
    isBleConnected = true;

    BLE2902 *cccDescKeyboard = (BLE2902 *)input_keyboard->getDescriptorByUUID(
        BLEUUID((uint16_t)0x2902));
    cccDescKeyboard->setNotifications(true);

    BLE2902 *cccDescMouse =
        (BLE2902 *)input_mouse->getDescriptorByUUID(BLEUUID((uint16_t)0x2902));
    cccDescMouse->setNotifications(true);

    Serial.println("Client connecté au clavier et souris HID Bluetooth.");
  }

  void onDisconnect(BLEServer *server) {
    isBleConnected = false;

    BLE2902 *cccDescKeyboard = (BLE2902 *)input_keyboard->getDescriptorByUUID(
        BLEUUID((uint16_t)0x2902));
    cccDescKeyboard->setNotifications(false);

    BLE2902 *cccDescMouse =
        (BLE2902 *)input_mouse->getDescriptorByUUID(BLEUUID((uint16_t)0x2902));
    cccDescMouse->setNotifications(false);

    Serial.println("Client déconnecté du clavier et souris HID Bluetooth.");
  }
};

// Callbacks pour les LEDs (Num Lock, Caps Lock, etc.)
class OutputCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *characteristic) {
    uint8_t *data = characteristic->getData();
    Serial.print("LED state (Bluetooth): ");
    Serial.println(*data, HEX);

    // Synchronisation des états des LEDs
    //deviceState.led_num = (*data & 0x01) != 0;  // Num Lock
    //deviceState.led_caps = (*data & 0x02) != 0; // Caps Lock

    // Suppression de la réactivation automatique de Caps Lock
    adbDevices.keyboardWriteLEDs(deviceState.led_num, deviceState.led_caps,
                                 deviceState.led_scroll);

    Serial.print("bluetooth LED Num Lock : ");
    Serial.println(deviceState.led_num ? "Allumée" : "Éteinte");
    Serial.print("bluetooth LED Caps Lock : ");
    Serial.println(deviceState.led_caps ? "Allumée" : "Éteinte");

#ifdef ARDUINO_ARCH_ESP32
    if (isBleConnected) {
      uint8_t buf[1] = {static_cast<uint8_t>((deviceState.led_caps << 1) |
                                             deviceState.led_num)};
      output_keyboard->setValue(buf, sizeof(buf));
      output_keyboard->notify();
    }
#endif
  }
};

void bluetoothTask(void *) {
  BLEDevice::init("Apple ADB Ressurector");
  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(new BleHIDCallbacks());

  hid = new BLEHIDDevice(server);
  input_keyboard = hid->inputReport(1);   // Report ID 1 pour le clavier
  input_mouse = hid->inputReport(2);      // Report ID 2 pour la souris
  output_keyboard = hid->outputReport(1); // Report ID 1 pour les LEDs clavier
  output_keyboard->setCallbacks(new OutputCallbacks());

  hid->manufacturer()->setValue("Maker Community");
  hid->pnp(0x02, 0xe502, 0xa111, 0x0210);
  hid->hidInfo(0x00, 0x02);

  BLESecurity *security = new BLESecurity();
  security->setAuthenticationMode(ESP_LE_AUTH_BOND);

  // Rapport HID pour clavier et souris
  hid->reportMap((uint8_t *)REPORT_MAP, sizeof(REPORT_MAP));
  hid->startServices();

  BLEAdvertising *advertising = server->getAdvertising();
  advertising->setAppearance(HID_KEYBOARD);
  advertising->addServiceUUID(hid->hidService()->getUUID());
  advertising->start();

  Serial.println("Bluetooth HID prêt.");
  delay(portMAX_DELAY);
}

void setupBluetoothTask() {
  xTaskCreate(bluetoothTask, "bluetooth", 20000, NULL, 5, NULL);
}

#endif

/**
 * @brief Initialise un périphérique ADB.
 *
 * @param addr Adresse du périphérique.
 * @param handler_id Identifiant du gestionnaire de périphérique.
 * @return true si l'initialisation a réussi, false sinon.
 */
bool initializeDevice(uint8_t addr, uint8_t handler_id) {
  bool error = false;
  adb_data<adb_register3> reg3 = {0}, mask = {0};
  reg3.data.device_handler_id = handler_id;
  mask.data.device_handler_id = 0xFF;
  return adbDevices.deviceUpdateRegister3(addr, reg3, mask.raw, &error) &&
         !error;
}

/**
 * @brief Fonction d'initialisation du programme.
 */
void setup() {
  pinMode(LED_PIN, OUTPUT);   // Configuration de la pin LED
  digitalWrite(LED_PIN, LOW); // État initial de la LED

  Serial.begin(9600);
  Serial.println("Initialisation du programme...");

#ifdef ARDUINO_ARCH_ESP32
  setupBluetoothTask(); // Lancer la tâche Bluetooth
#endif

  hid_keyboard_init();
  hid_mouse_init();
  Serial.println("HID  initialisé.");

#ifdef ARDUINO_ARCH_STM32
  dac_cv_manager_init();
  Serial.println("Système DAC/CV initialisé.");
  
  cv_modulation_init();
  Serial.println("Système de modulation CV initialisé.");
#endif

  adb.init(ADB_PIN, true);
  Serial.println("Bus ADB initialisé.");

  delay(1000);

  deviceState.keyboard_present =
      initializeDevice(ADBKey::Address::KEYBOARD, 0x03);
  Serial.print("Clavier détecté : ");
  Serial.println(deviceState.keyboard_present ? "Oui" : "Non");

  deviceState.mouse_present = initializeDevice(ADBKey::Address::MOUSE, 0x02);
  Serial.print("Souris détectée : ");
  Serial.println(deviceState.mouse_present ? "Oui" : "Non");

  digitalWrite(LED_PIN, HIGH); // Allumer la LED après l'initialisation

  adbDevices.keyboardWriteLEDs(deviceState.led_num, deviceState.led_caps,
                               deviceState.led_scroll);
  Serial.println("LEDs initialisées.");

#ifdef ARDUINO_ARCH_STM32
  // Message d'accueil pour les commandes debug
  Serial.println("\n=== DEBUG CV/FM DISPONIBLE ===");
  Serial.println("Tapez 'help' dans le moniteur série pour les commandes debug");
  Serial.println("==============================\n");
#endif
}

/**
 * @brief Gère les événements du clavier.
 */
void handleKeyboard() {
  static hid_key_report key_report = {0};
  bool error = false;

  auto key_press = adbDevices.keyboardReadKeyPress(&error);
  if (error) {
    return;
  }

  bool report_changed =
      hid_keyboard_set_keys_from_adb_register(&key_report, key_press);

  // Gestion de Caps Lock
  if (key_press.data.key0 == ADBKey::KeyCode::CAPS_LOCK ||
      key_press.data.key1 == ADBKey::KeyCode::CAPS_LOCK) {
    bool is_pressed = (key_press.data.key0 == ADBKey::KeyCode::CAPS_LOCK &&
                       !key_press.data.released0) ||
                      (key_press.data.key1 == ADBKey::KeyCode::CAPS_LOCK &&
                       !key_press.data.released1);

    if (is_pressed) {
      // Activer Caps Lock
      deviceState.led_caps = true;
      Serial.println("Caps Lock activé.");
      report_changed = true;
    
      // Envoyer un événement de pression pour Caps Lock
      key_report.keys[0] = ADBKey::KeyCode::CAPS_LOCK;
      hid_keyboard_send_report(&key_report);
      Serial.println("Événement de pression de Caps Lock envoyé.");

      delay(100); // Attendre un court instant pour éviter les rebonds
      // Envoyer un événement de relâchement pour Caps Lock
      key_report.keys[0] = 0;
      hid_keyboard_send_report(&key_report);
      Serial.println("Événement de relâchement de Caps Lock envoyé.");
    } else {
      // Désactiver Caps Lock au relâchement
      deviceState.led_caps = false;
      Serial.println("Caps Lock désactivé.");
      report_changed = true;

      // Envoyer un événement de pression pour Caps Lock
      key_report.keys[0] = ADBKey::KeyCode::CAPS_LOCK;
      hid_keyboard_send_report(&key_report);
      Serial.println("Événement de pression de Caps Lock envoyé.");
      delay(100); // Attendre un court instant pour éviter les rebonds
                  // Envoyer un événement de relâchement pour Caps Lock
      key_report.keys[0] = 0;
      hid_keyboard_send_report(&key_report);
      Serial.println("Événement de relâchement de Caps Lock envoyé.");
    }
  }

  // Gestion de Num Lock
  if ((key_press.data.key0 == ADBKey::KeyCode::NUM_LOCK &&
       !key_press.data.released0) ||
      (key_press.data.key1 == ADBKey::KeyCode::NUM_LOCK &&
       !key_press.data.released1)) {
    deviceState.led_num = !deviceState.led_num;
    Serial.print("Num Lock LED (ADB) : ");
    Serial.println(deviceState.led_num ? "Allumée" : "Éteinte");
    report_changed = true;
  }

  if (report_changed) {
    Serial.println("Rapport clavier mis à jour.");
    hid_keyboard_send_report(&key_report);

#ifdef ARDUINO_ARCH_ESP32
    if (isBleConnected) {
      uint8_t buf[1] = {static_cast<uint8_t>((deviceState.led_caps << 1) |
                                             deviceState.led_num)};
      output_keyboard->setValue(buf, sizeof(buf));
      output_keyboard->notify();
    }
#endif
  }
}

/**
 * @brief Gère les événements de la souris.
 */
void handleMouse() {
  bool error = false;

  auto mouse_data = adbDevices.mouseReadData(&error);
  if (error || mouse_data.raw == 0) {
    return;
  }

  int8_t mouse_x = adbMouseConvertAxis(mouse_data.data.x_offset);
  int8_t mouse_y = adbMouseConvertAxis(mouse_data.data.y_offset);

  Serial.print("Mouvement souris - X: ");
  Serial.print(mouse_x);
  Serial.print(", Y: ");
  Serial.println(mouse_y);

  // Contrôle CV avec la souris (STM32 uniquement)
#ifdef ARDUINO_ARCH_STM32
  // Enregistrer l'activité souris
  if (mouse_x != 0 || mouse_y != 0) {
    last_mouse_activity = millis();
    
    // Mise à jour des valeurs CV cumulatives
    dac_cv_update_cumulative(mouse_x, mouse_y);
    
    // Mise à jour de la modulation FM avec debug intégré
    cv_modulation_update_fm(mouse_x, mouse_y);
    
    Serial.print("Valeurs CV mises à jour - CV1: ");
    Serial.print(dac_cv_get_cv1_value());
    Serial.print(", CV2: ");
    Serial.println(dac_cv_get_cv2_value());
  }
  
  // Contrôle du signal GATE avec le bouton de la souris
  bool button_pressed = (mouse_data.data.button == 0); // ADB mouse: 0 = pressed, 1 = released
  dac_cv_set_gate(button_pressed);
  
  if (button_pressed) {
    Serial.println("GATE: ON");
  }
#endif

  // Envoyer le rapport HID pour la souris
  hid_mouse_send_report(mouse_data.data.button ? 0 : 1, mouse_x, mouse_y);

#ifdef ARDUINO_ARCH_ESP32
  if (isBleConnected) {
    uint8_t buf[4] = {
        static_cast<uint8_t>(mouse_data.data.button ? 0 : 1), // Bouton
        static_cast<uint8_t>(mouse_x),                       // Déplacement X
        static_cast<uint8_t>(mouse_y),                       // Déplacement Y
        0                                                   // Molette (non utilisée)
    };
    input_mouse->setValue(buf, sizeof(buf));
    input_mouse->notify();
    Serial.println("Rapport HID souris envoyé via Bluetooth.");
  }
#endif
}

#ifdef ARDUINO_ARCH_STM32
/**
 * @brief Affiche l'état actuel du système CV (pour débogage)
 */
void debugCVState() {
  uint16_t cv1, cv2;
  bool gate_state;
  dac_cv_get_state(&cv1, &cv2, &gate_state);
  
  Serial.print("État CV - CV1: ");
  Serial.print(cv1);
  Serial.print(" (");
  Serial.print((float)cv1 * 3.3f / 4095.0f, 2);
  Serial.print("V), CV2: ");
  Serial.print(cv2);
  Serial.print(" (");
  Serial.print((float)cv2 * 3.3f / 4095.0f, 2);
  Serial.print("V), GATE: ");
  Serial.println(gate_state ? "HIGH" : "LOW");
}

/**
 * @brief Active le debug détaillé de la modulation FM (pour diagnostique)
 */
void enableFMDebug() {
  cv_modulation_set_fm_debug(true);
  Serial.println("Debug FM activé. Utilisez la souris pour voir les détails.");
}

/**
 * @brief Désactive le debug détaillé de la modulation FM  
 */
void disableFMDebug() {
  cv_modulation_set_fm_debug(false);
  Serial.println("Debug FM désactivé.");
}

/**
 * @brief Affiche les statistiques de performance du debug FM
 */
void showFMPerformanceStats() {
  cv_modulation_debug_performance_stats();
}

/**
 * @brief Affiche un rapport complet sur la modulation FM
 */
void showFMReport() {
  cv_modulation_debug_fm_report();
}

/**
 * @brief Lance un test automatique de la modulation FM
 */
void testFMModulation(uint32_t duration_ms = 5000) {
  Serial.print("Lancement du test FM pour ");
  Serial.print(duration_ms);
  Serial.println("ms...");
  cv_modulation_test_fm(duration_ms);
}

/**
 * @brief Test automatique de toutes les fonctionnalités CV
 */
void runFullCVTest() {
  Serial.println("\n=== TEST COMPLET DU SYSTÈME CV ===");
  
  // Test 1: Écriture directe des CV
  Serial.println("Test 1: Écriture directe des CV...");
  dac_cv_write_direct(1, 1024);  // CV1 à ~0.8V
  dac_cv_write_direct(2, 2048);  // CV2 à ~1.65V
  delay(1000);
  debugCVState();
  
  // Test 2: Test du GATE
  Serial.println("Test 2: Signal GATE...");
  dac_cv_set_gate(true);
  delay(500);
  Serial.println("GATE activé");
  dac_cv_set_gate(false);
  delay(500);
  Serial.println("GATE désactivé");
  
  // Test 3: Portamento
  Serial.println("Test 3: Portamento CV1...");
  cv_modulation_start_portamento(1, 3072);  // Transition vers ~2.5V
  delay(2000);
  
  // Test 4: Vibrato
  Serial.println("Test 4: Vibrato sur CV2...");
  cv_modulation_configure_vibrato(true, 3.0, 150);
  delay(3000);
  cv_modulation_set_vibrato(false);
  
  // Test 5: Réinitialisation
  Serial.println("Test 5: Réinitialisation...");
  dac_cv_reset_values();
  delay(500);
  debugCVState();
  
  Serial.println("Test complet terminé !\n");
}

/**
 * @brief Calibrage et test des CV avec paliers
 */
void calibrateCVOutputs() {
  Serial.println("\n=== CALIBRAGE DES SORTIES CV ===");
  
  uint16_t test_values[] = {0, 512, 1024, 1536, 2048, 2560, 3072, 3584, 4095};
  int num_values = sizeof(test_values) / sizeof(test_values[0]);
  
  Serial.println("Calibrage CV1 (paliers de tension):");
  for (int i = 0; i < num_values; i++) {
    dac_cv_write_direct(1, test_values[i]);
    Serial.print("CV1 = ");
    Serial.print(test_values[i]);
    Serial.print(" -> ");
    Serial.print((test_values[i] * 3.3 / 4096.0), 3);
    Serial.println("V");
    delay(800);
  }
  
  delay(1000);
  
  Serial.println("Calibrage CV2 (paliers de tension):");
  for (int i = 0; i < num_values; i++) {
    dac_cv_write_direct(2, test_values[i]);
    Serial.print("CV2 = ");
    Serial.print(test_values[i]);
    Serial.print(" -> ");
    Serial.print((test_values[i] * 3.3 / 4096.0), 3);
    Serial.println("V");
    delay(800);
  }
  
  // Retour à des valeurs neutres
  dac_cv_write_direct(1, 2048);  // 1.65V
  dac_cv_write_direct(2, 2048);  // 1.65V
  
  Serial.println("Calibrage terminé - CV1 et CV2 à 1.65V\n");
}

/**
 * @brief Active le vibrato sur les CV
 */
void enableVibrato() {
  cv_modulation_set_vibrato(true);
  Serial.println("Vibrato activé avec paramètres par défaut");
}

/**
 * @brief Désactive le vibrato
 */
void disableVibrato() {
  cv_modulation_set_vibrato(false);
  Serial.println("Vibrato désactivé");
}

/**
 * @brief Configure les paramètres du vibrato
 */
void configureVibrato(float frequency, uint16_t depth) {
  cv_modulation_configure_vibrato(true, frequency, depth);
  Serial.print("Vibrato configuré - Fréquence: ");
  Serial.print(frequency);
  Serial.print("Hz, Profondeur: ");
  Serial.println(depth);
}

/**
 * @brief Configure la vitesse du portamento
 */
void configurePortamentoSpeed(float speed) {
  cv_modulation_configure_portamento_speed(speed);
  Serial.print("Vitesse portamento configurée: ");
  Serial.println(speed);
}

/**
 * @brief Lance un test de portamento
 */
void testPortamento() {
  Serial.println("Test portamento CV1: 1024 -> 3072");
  cv_modulation_start_portamento(1, 3072);
  delay(2000);
  Serial.println("Test portamento CV2: 2048 -> 512");
  cv_modulation_start_portamento(2, 512);
  delay(2000);
  Serial.println("Test portamento terminé");
}

/**
 * @brief Réinitialise tous les paramètres CV
 */
void resetAllCV() {
  dac_cv_reset_values();
  cv_modulation_set_vibrato(false);
  cv_modulation_reset_cv_values(); // Remet les CV modifiées par souris au centre
  Serial.println("Tous les paramètres CV réinitialisés (y compris modifications souris)");
}

/**
 * @brief Affiche l'état détaillé de tous les systèmes
 */
void showFullSystemState() {
  uint16_t cv1, cv2;
  bool gate_state;
  
  Serial.println("\n=== ÉTAT COMPLET DU SYSTÈME ===");
  
  // État des CV et GATE
  dac_cv_get_state(&cv1, &cv2, &gate_state);
  Serial.print("CV1: ");
  Serial.print(cv1);
  Serial.print(" | CV2: ");
  Serial.print(cv2);
  Serial.print(" | GATE: ");
  Serial.println(gate_state ? "ON" : "OFF");
  
  // Statistiques de performance
  cv_modulation_debug_performance_stats();
  
  // Rapport FM complet
  cv_modulation_debug_fm_report();
  
  Serial.println("==============================\n");
}

/**
 * @brief Analyse une commande avec paramètres
 */
bool parseCommandWithParams(String command, String& base_cmd, float& param1, uint16_t& param2) {
  int space_index = command.indexOf(' ');
  if (space_index == -1) {
    base_cmd = command;
    return false;
  }
  
  base_cmd = command.substring(0, space_index);
  String params = command.substring(space_index + 1);
  
  int comma_index = params.indexOf(',');
  if (comma_index != -1) {
    param1 = params.substring(0, comma_index).toFloat();
    param2 = params.substring(comma_index + 1).toInt();
    return true;
  } else {
    param1 = params.toFloat();
    param2 = 0;
    return true;
  }
}

/**
 * @brief Gère les commandes série pour le debug CV/FM
 */
void handleSerialCommands() {
  if (Serial.available()) {
    String command = Serial.readStringUntil('\n');
    command.trim();
    command.toLowerCase();
    
    // Analyse des paramètres pour les commandes avancées
    String base_cmd;
    float param1 = 0;
    uint16_t param2 = 0;
    bool has_params = parseCommandWithParams(command, base_cmd, param1, param2);
    
    // === COMMANDES FM ===
    if (command == "fm debug on") {
      enableFMDebug();
    }
    else if (command == "fm debug off") {
      disableFMDebug();
    }
    else if (command == "fm report") {
      showFMReport();
    }
    else if (command == "fm stats") {
      showFMPerformanceStats();
    }
    else if (command == "fm test") {
      testFMModulation(3000);
    }
    else if (command == "fm test long") {
      testFMModulation(10000);
    }
    else if (base_cmd == "fm test" && has_params) {
      testFMModulation((uint32_t)(param1 * 1000)); // Paramètre en secondes
    }
    
    // === COMMANDES VIBRATO ===
    else if (command == "vibrato on") {
      enableVibrato();
    }
    else if (command == "vibrato off") {
      disableVibrato();
    }
    else if (base_cmd == "vibrato config" && has_params) {
      if (param2 > 0) {
        configureVibrato(param1, param2);
      } else {
        cv_modulation_set_vibrato_params(param1, 100); // Profondeur par défaut
        Serial.print("Vibrato fréquence mise à jour: ");
        Serial.print(param1);
        Serial.println("Hz");
      }
    }
    
    // === COMMANDES PORTAMENTO ===
    else if (base_cmd == "portamento speed" && has_params) {
      configurePortamentoSpeed(param1);
    }
    else if (command == "portamento test") {
      testPortamento();
    }
    
    // === COMMANDES CV ===
    else if (command == "cv state") {
      debugCVState();
    }
    else if (command == "cv reset") {
      resetAllCV();
    }
    else if (base_cmd == "cv direct" && has_params) {
      // Format: "cv direct 1,2048" pour canal 1, valeur 2048
      dac_cv_write_direct((uint32_t)param1, (uint16_t)param2);
      Serial.print("CV");
      Serial.print((int)param1);
      Serial.print(" mise à ");
      Serial.println(param2);
    }
    
    // === COMMANDES SYSTÈME ===
    else if (command == "system state") {
      showFullSystemState();
    }
    else if (command == "system reset") {
      resetAllCV();
      cv_modulation_set_fm_debug(false);
      Serial.println("Système CV complet réinitialisé");
    }
    else if (command == "test full") {
      runFullCVTest();
    }
    else if (command == "calibrate") {
      calibrateCVOutputs();
    }
    
    // === AIDE ===
    else if (command == "help" || command == "?") {
      Serial.println("\n=== COMMANDES DEBUG COMPLÈTES ===");
      Serial.println("--- MODULATION FM ---");
      Serial.println("fm debug on/off   - Active/désactive le debug FM optimisé");
      Serial.println("fm report         - Rapport FM complet");
      Serial.println("fm stats          - Statistiques performance");
      Serial.println("fm test [sec]     - Test FM (durée optionnelle en sec)");
      Serial.println("fm test long      - Test FM long (10s)");
      Serial.println("");
      Serial.println("--- VIBRATO ---");
      Serial.println("vibrato on/off    - Active/désactive le vibrato");
      Serial.println("vibrato config f,d - Configure fréquence(Hz) et profondeur");
      Serial.println("                    Ex: vibrato config 5.0,200");
      Serial.println("");
      Serial.println("--- PORTAMENTO ---");
      Serial.println("portamento speed s - Configure vitesse (0.1-10.0)");
      Serial.println("portamento test    - Test automatique portamento");
      Serial.println("");
      Serial.println("--- CONTRÔLE CV ---");
      Serial.println("cv state          - État actuel des CV et GATE");
      Serial.println("cv reset          - Réinitialise toutes les CV");
      Serial.println("cv direct c,v     - Écrit valeur directe sur canal");
      Serial.println("                    Ex: cv direct 1,2048");
      Serial.println("");
      Serial.println("--- SYSTÈME ---");
      Serial.println("system state      - État complet du système");
      Serial.println("system reset      - Réinitialisation complète");
      Serial.println("test full         - Test complet de toutes les fonctionnalités");
      Serial.println("calibrate         - Calibrage des sorties CV (paliers)");
      Serial.println("help ou ?         - Affiche cette aide");
      Serial.println("=================================\n");
    }
    else if (command.length() > 0) {
      Serial.print("Commande inconnue: '");
      Serial.print(command);
      Serial.println("'. Tapez 'help' pour l'aide complète.");
    }
  }
}
#endif

/**
 * @brief Boucle principale du programme.
 */
void loop() {
  // Gestion des commandes série pour le debug (STM32 uniquement)
#ifdef ARDUINO_ARCH_STM32
  handleSerialCommands();
#endif

  if (deviceState.keyboard_present) {
    //  Serial.println("Gestion du clavier...");
    handleKeyboard();
    delay(POLL_DELAY);
  }

  if (deviceState.mouse_present) {
    //  Serial.println("Gestion de la souris...");
    handleMouse();
    delay(POLL_DELAY);
  }
  
  // Traitement continu des modulations CV (portamento, vibrato, FM)
#ifdef ARDUINO_ARCH_STM32
  dac_cv_process_modulations();
  
  // Vérifier le timeout et réinitialiser les CV si nécessaire
  if (last_mouse_activity > 0 && (millis() - last_mouse_activity) > CV_RESET_TIMEOUT) {
    dac_cv_reset_values();
    last_mouse_activity = 0; // Éviter de répéter la réinitialisation
    Serial.println("CV réinitialisées (timeout inactivité souris).");
  }
#endif
}

#endif