# Gestionnaire DAC/CV centralisé - Architecture

## Vue d'ensemble

Le gestionnaire `dac_cv_manager` centralise toutes les fonctionnalités liées aux sorties DAC, CV et GATE du STM32F3. Cette refactorisation améliore l'organisation du code et facilite la maintenance.

## Fichiers impliqués

### Nouveaux fichiers créés :
- **`dac_cv_manager.h`** : Interface publique du gestionnaire DAC/CV/GATE
- **`dac_cv_manager.cpp`** : Implémentation complète du gestionnaire

### Fichiers modifiés :
- **`hid_mouse.cpp`** : Utilise maintenant le gestionnaire centralisé
- **`hid_mouse.h`** : Simplifié, redirige vers le gestionnaire
- **`hid_keyboard.cpp`** : Utilise le gestionnaire pour le portamento
- **`main.cpp`** : Appelle le gestionnaire pour les modulations
- **`cv_modulation.h`** : Ajout de fonctions de configuration
- **`cv_modulation.cpp`** : Ajout des implémentations correspondantes

## Architecture du gestionnaire DAC/CV

### Structure hiérarchique :
```
dac_cv_manager (niveau haut)
    │
    ├── Hardware DAC (HAL STM32F3)
    │   ├── DAC1 Canal 1 (PA4) → CV1
    │   └── DAC1 Canal 2 (PA5) → CV2
    │
    ├── GATE Control (PA0)
    │
    └── cv_modulation (niveau bas)
        ├── Portamento (transitions douces)
        ├── Vibrato LFO
        └── FM Modulation (souris)
```

### Responsabilités du gestionnaire :

#### 1. **Gestion matérielle**
- Initialisation des DAC STM32F3 (HAL API)
- Configuration des broches PA4, PA5 (DAC) et PA0 (GATE)
- Écriture directe sur les DACs avec protection des valeurs

#### 2. **Interface unifiée**
```cpp
// Initialisation/fermeture
void dac_cv_manager_init(void);
void dac_cv_manager_deinit(void);

// Contrôle direct
void dac_cv_write_direct(uint32_t channel, uint16_t value);
void dac_cv_set_gate(bool state);

// Modulation avancée
void dac_cv_start_portamento(uint8_t cv_channel, uint16_t target_cv);
void dac_cv_update_fm_modulation(int8_t mouse_x, int8_t mouse_y);
void dac_cv_process_modulations(void);

// Souris (accumulation)
void dac_cv_update_cumulative(int8_t offset_x, int8_t offset_y);
```

#### 3. **Configuration dynamique**
```cpp
// Configuration du vibrato
void dac_cv_configure_vibrato(bool enabled, float frequency, uint16_t depth);

// Configuration du portamento  
void dac_cv_configure_portamento_speed(float speed);

// Obtention de l'état
void dac_cv_get_state(uint16_t* cv1_value, uint16_t* cv2_value, bool* gate_state);
```

## Intégration dans le code existant

### 1. **Souris (`hid_mouse.cpp`)**
```cpp
// Avant (code direct DAC)
HAL_DAC_SetValue(&hdac1, DAC_CHANNEL_1, DAC_ALIGN_12B_R, value);

// Maintenant (gestionnaire centralisé)
dac_cv_update_cumulative(offset_x, offset_y);
dac_cv_set_gate(button);
dac_cv_update_fm_modulation(offset_x, offset_y);
```

### 2. **Clavier (`hid_keyboard.cpp`)**
```cpp
// Avant (appel direct modulation)
cv_modulation_start_portamento(1, base_cv_value);

// Maintenant (via gestionnaire)
dac_cv_start_portamento(1, base_cv_value);
```

### 3. **Boucle principale (`main.cpp`)**
```cpp
// Avant
cv_modulation_process();

// Maintenant
dac_cv_process_modulations();
```

## Avantages de cette architecture

### ✅ **Centralisation**
- Un seul point d'entrée pour toutes les fonctions DAC/CV/GATE
- Configuration unifiée et cohérente
- Gestion centralisée des ressources matérielles

### ✅ **Abstraction**
- Les modules utilisateurs n'ont plus besoin de connaître les détails HAL
- Interface simple et intuitive
- Protection automatique des valeurs DAC

### ✅ **Maintenance**
- Code DAC/CV isolé dans un module dédié
- Modifications futures centralisées
- Tests et debugging simplifiés

### ✅ **Compatibilité**
- Fonctions de redirection pour maintenir la compatibilité
- Migration progressive possible
- Pas de rupture de l'API existante

## Variables partagées

Les variables `current_cv1_value` et `current_cv2_value` restent accessibles :
- **Déclarées** dans `dac_cv_manager.cpp`
- **Exposées** via `extern` dans `dac_cv_manager.h`
- **Utilisées** par les systèmes keyboard/mouse/modulation

## Configuration matérielle

### Broches STM32F3 Discovery :
- **PA4** : DAC1_OUT1 → CV1 (0-3.3V)
- **PA5** : DAC1_OUT2 → CV2 (0-3.3V)  
- **PA0** : GPIO → GATE (0V/3.3V)

### Paramètres DAC :
- **Résolution** : 12-bit (0-4095)
- **Trigger** : Software (DAC_TRIGGER_NONE)
- **Buffer** : Enabled (DAC_OUTPUTBUFFER_ENABLE)
- **Alignment** : Right (DAC_ALIGN_12B_R)

## Utilisation recommandée

### Initialisation (une seule fois) :
```cpp
dac_cv_manager_init(); // Dans hid_mouse_init()
```

### Boucle principale (régulière) :
```cpp
dac_cv_process_modulations(); // ~200Hz dans main loop
```

### Configuration optionnelle :
```cpp
// Vibrato actif, 5Hz, profondeur 50
dac_cv_configure_vibrato(true, 5.0f, 50);

// Portamento rapide
dac_cv_configure_portamento_speed(0.08f);
```

Cette architecture offre une base solide pour les futures évolutions du système de modulation CV, tout en maintenant la simplicité d'utilisation pour les modules existants.
