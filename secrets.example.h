// Esp-32-S3-Teclado-Mouse — firmware do ESP32-S3
// Copyright (c) 2026 Alexandre Ferreira
// https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
// Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT
//
// ============ CONFIGURAÇÕES / SETTINGS ============
// Copie este arquivo para "secrets.h" e preencha com os seus dados.
// Copy this file to "secrets.h" and fill in your own data.
// O secrets.h está no .gitignore: nunca envie o seu PIN para o GitHub.

#pragma once

// Nome que aparece na lista de Bluetooth do celular.
const char* NOME_BLUETOOTH = "ESP32-Teclado";

// PIN de 6 dígitos pedido pelo Android na hora de parear (000000 a 999999).
// Escolha um número seu: não use 123456, 000000 nem o PIN do exemplo.
const uint32_t PIN_PAREAMENTO = 111111;

// Layout ao ligar: false = americano (US), true = ABNT2 (pt_BR).
// O app troca o layout a qualquer momento.
const bool LAYOUT_ABNT2_AO_LIGAR = false;

// LED RGB da placa (GPIO 48 na ESP32-S3 DevKitC-1 v1.0; 38 na v1.1). -1 desliga o LED.
const int PINO_LED_RGB = 48;
