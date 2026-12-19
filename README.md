# Medidor de Fuerza Electrónico mediante Galgas Extensiométricas (Báscula Digital 100 kg)

Proyecto final del curso de **Instrumentación Industrial** (Ciclo VIII)  
**Universidad Nacional de Piura (UNP)** — Facultad de Ciencias  
Escuela Profesional de Ingeniería Electrónica y Telecomunicaciones  

**Autores:**
* Nestor Ivan Trelles Flores
* María Teresita de los Ángeles Barrientos Morante

**Docente:** Mg. Ing. Roosebelt Yonatan Carmen Aguirre  

---
<img width="1337" height="599" alt="image" src="https://github.com/user-attachments/assets/8c9d371f-eec8-46ec-a99e-ebec1870ba27" />

## Descripción General

Prototipo funcional de una **báscula digital de plataforma de hasta 100 kg**, basada en dos celdas de carga de punto único (`GUANG CE YZC-1B` de 50 kg c/u) conectadas en paralelo, una etapa de amplificación de instrumentación con **AD620** fabricada en PCB dedicada y procesamiento digital de señales (DSP) en **Arduino Uno R3 (ATmega328P)** con visualización local en pantalla **LCD 16x2 I²C**.

---

## Especificaciones de Hardware

* **Sensores de Peso:** 2 celdas de carga `GUANG CE YZC-1B` (50 kg c/u, sensibilidad $2.0\text{ mV/V}$, impedancia $1000 \pm 20\,\Omega$) en paralelo ($500\,\Omega$ eq., capacidad conjunta **100 kg**).
* **Acondicionador de Señal:** Amplificador de instrumentación **AD620** en placa PCB dedicada (diseñada en Proteus ISIS/ARES).
  * Ganancia fija: **$G = 248$** ($R_G = 200\,\Omega$).
  * Ajuste de *offset* en reposo: Trimpot multivuelta de $10\text{ k}\Omega$ en Pin 5 (`REF`) $\rightarrow V_{\text{cero}} = 0.30\text{ V}$.
  * Alimentación simétrica: **$\pm 5.0\text{ V}$** (Pin 7 `+5V` / Pin 4 `-5V`).
* **Microcontrolador:** **Arduino Uno R3** (ATmega328P, 16 MHz, ADC de 10 bits). Alimentación USB con tierra común (`GND`).
* **Interfaz HMI:**
  * Pantalla alfanumérica **LCD 16x2** con adaptador **I²C** (`A4/SDA`, `A5/SCL`).
  * Switch basculante fijo **`KCD1-101`** (Encendido/Apagado en modo *Standby* — **Pin D7**).
  * Pulsador momentáneo de **Tara / Cero** (**Pin D6**).

---

## Mapa de Pines (Arduino Uno)

| Componente | Pin Arduino | Modo / Interfaz | Función |
| :--- | :---: | :---: | :--- |
| Salida AD620 (Pin 6) | `A0` | Analógico (10 bits) | Lectura de voltaje acondicionado ($V_{\text{out}}$) |
| Switch `KCD1-101` | `D7` | `INPUT_PULLUP` | Encendido (`I` = `LOW`) / Apagado (`O` = `HIGH`) |
| Pulsador Tara | `D6` | `INPUT_PULLUP` | Puesta a cero / Tara (400 muestras) |
| Módulo LCD I²C (`SDA`) | `A4` | Bus I²C | Datos seriales hacia `PCF8574` |
| Módulo LCD I²C (`SCL`) | `A5` | Bus I²C | Reloj síncrono hacia `PCF8574` |
| Telemetría PC | `USB (D0/D1)` | UART (`9600 bps`) | Monitor Serie y comandos `'T'` / `'R'` |

---

## Características del Firmware (`galgas.ino`)

* **Autodetección I²C:** Detecta automáticamente si el módulo LCD usa dirección `0x27` o `0x3F`.
* **Control de Switch Fijo (`D7`):** Lectura por nivel lógico (`establecerEstadoEncendido()`), eliminando bloqueos y respondiendo al primer toque.
* **Filtrado Digital Híbrido (DSP):**
  * **Media Recortada (*Trimmed Mean*, $N=100$):** Ordena 100 lecturas del ADC, descarta el 25% inferior y 25% superior y promedia las 50 muestras centrales.
  * **Filtro EMA Adaptativo:** $\alpha = 0.70$ para cambios rápidos ($> 35\text{ mV}$) y $\alpha = 0.06$ para máxima estabilidad en reposo.
* **Auto-Cero por Histéresis:** Compensa gradualmente la recuperación elástica de la estructura de madera ($|\Delta V| < 20\text{ mV}$) y aplica zona muerta de $\pm 8\text{ mV}$.
* **Enclavamiento `[FIJO]`:** Bloquea la lectura en pantalla cuando el peso ($\ge 3.0\text{ kg}$) varía menos de $\pm 1.5\text{ kg}$ durante 4 ciclos consecutivos.
* **Uso de Memoria:** 28% Flash (`9254 bytes`) / 40% SRAM (`830 bytes`).

---

## Calibración y Resultados Experimentales

* **Tensión de Referencia Real ($V_{\text{REF}}$):** `3.78 V`
* **Factor de Calibración Final:** `112.5 kg/V` *(ajustable en `factorCalibracionKg`)*

| Carga Patrón (kg) | $V_{\text{out}}$ (V) | $\Delta V$ (V) | Lectura LCD | Estado |
| :---: | :---: | :---: | :---: | :---: |
| 0.0 kg | 0.30 V | 0.00 V | `0 kg` | Dinámico |
| 15.0 kg | 0.52 V | 0.22 V | `15 kg` | `[FIJO]` |
| 30.0 kg | 0.74 V | 0.44 V | `30 kg` | `[FIJO]` |
| 50.0 kg | 1.03 V | 0.73 V | `50 kg` | `[FIJO]` |
| 75.0 kg | 1.40 V | 1.10 V | `75 kg` | `[FIJO]` |
| 90.0 kg | 1.62 V | 1.32 V | `90 kg` | `[FIJO]` |

Ver demostración de la báscula de 100 kg en funcionamiento
https://drive.google.com/file/d/1uBewaNWnwiubo6TFSNSIzcjGtq4K_D6P/view?usp=sharing
