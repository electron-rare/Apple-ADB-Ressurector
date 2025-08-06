#!/bin/bash

# Script de test de compilation basique pour vérifier la syntaxe

echo "=== Test de compilation basique ==="

# Définir les chemins
PROJECT_DIR="/Users/electron_rare/Documents/Lelectron_rare/Github_Code/Apple-ADB-Ressurector"
SRC_DIR="$PROJECT_DIR/src"

# Vérification basique de la syntaxe C++ avec gcc (sans compilation complète)
echo "Test syntaxe cv_modulation.cpp..."

g++ -fsyntax-only \
    -DARDUINO_ARCH_STM32 \
    -DM_PI=3.14159265359 \
    -DM_PI_2=1.57079632679 \
    -I"$SRC_DIR" \
    -std=c++11 \
    "$SRC_DIR/cv_modulation.cpp" 2>&1 | head -10

echo "=== Fin du test ==="
