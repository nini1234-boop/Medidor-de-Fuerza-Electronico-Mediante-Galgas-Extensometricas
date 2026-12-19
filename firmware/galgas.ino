// BÁSCULA DIGITAL 100 KG 

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);

//PINES DE SENSOR Y BOTONES FÍSICOS
const int PIN_SENSOR = A0;            // Pin 6 del AD620 
const int PIN_BTN_POWER = 7;          // Switch Encendido / Apagado (PIN D7)
const int PIN_BTN_TARA  = 6;          // Botón Tara / Cero (PIN D6)

//REFERENCIA ELÉCTRICA Y CALIBRACIÓN
const float V_REF_ARDUINO = 3.78;     // Voltaje real medido entre 5V y GND
float factorCalibracionKg = 112.5;    // Factor exacto (81 kg / 0.72 V)

//VARIABLES DE FILTRADO, CERO Y BLOQUEO DE ESTABILIDAD
const int NUM_MUESTRAS = 100;         
float adcTara = 0.0;                  
float voltajeTara = 0.0;              
float voltajeFiltrado = 0.0;          
bool primerCiclo = true;
int ciclosEnReposo = 0;

bool pesoBloqueado = false;
float pesoFijo = 0.0;
float ultimoPesoLeido = 0.0;
float sumaEstable = 0.0;
int contadorEstable = 0;

//ESTADO DE ENCENDIDO / APAGADO Y ANTIRREBOTE
bool basculaEncendida = false;
unsigned long ultimoTiempoTara  = 0;

void setup() {
  Serial.begin(9600);
  Wire.begin();

  //Configuramos los controles usando resistencias internas del Arduino
  pinMode(PIN_BTN_POWER, INPUT_PULLUP);
  pinMode(PIN_BTN_TARA, INPUT_PULLUP);

  // Detecta dirección I2C (0x27 o 0x3F)
  Wire.beginTransmission(0x3F);
  if (Wire.endTransmission() == 0) {
    lcd = LiquidCrystal_I2C(0x3F, 16, 2);
  }

  lcd.init();

  // Verifica la posición inicial del switch en D7 al arrancar
  if (digitalRead(PIN_BTN_POWER) == LOW) {
    basculaEncendida = true;
    lcd.backlight();
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("BASCULA 100 KG");
    lcd.setCursor(0, 1);
    lcd.print("Iniciando...");
    delay(800);
    reiniciarCero();
  } else {
    basculaEncendida = false;
    lcd.clear();
    lcd.noBacklight();
    lcd.noDisplay();
  }
}

void loop() {
  //REVISAR SWITCH FIJO DE ENCENDIDO / APAGADO (PIN DIGITAL 7)
  // Posición I (cerrado a GND) = LOW -> Encendido
  // Posición O (abierto)       = HIGH -> Apagado
  bool estadoSwitch = (digitalRead(PIN_BTN_POWER) == LOW);

  if (estadoSwitch != basculaEncendida) {
    delay(50); // Antirrebote mecánico de la tecla
    estadoSwitch = (digitalRead(PIN_BTN_POWER) == LOW);
    if (estadoSwitch != basculaEncendida) {
      establecerEstadoEncendido(estadoSwitch);
    }
  }

  // Si la báscula está en modo apagado, no lee ni actualiza pantalla
  if (!basculaEncendida) {
    delay(50);
    return;
  }

  //REVISAR BOTÓN FÍSICO DE TARA (PIN DIGITAL 6)
  if (digitalRead(PIN_BTN_TARA) == LOW) {
    if (millis() - ultimoTiempoTara > 350) { // Filtro antirrebote
      ultimoTiempoTara = millis();
      reiniciarCero();
      unsigned long tEspera = millis();
      while (digitalRead(PIN_BTN_TARA) == LOW && (millis() - tEspera < 1000));
    }
  }

  //REVISAR COMANDO 'T' O 'R' EN CONSOLA SERIE
  if (Serial.available() > 0) {
    char tecla = Serial.read();
    if (tecla == 'T' || tecla == 't' || tecla == 'R' || tecla == 'r') {
      while (Serial.available() > 0) Serial.read();
      reiniciarCero();
    }
  }

  //LECTURA Y FILTRADO DEL SENSOR
  float adcActual = leerADCEstable(NUM_MUESTRAS);
  float voltajeCrudo = adcActual * (V_REF_ARDUINO / 1023.0);

  if (primerCiclo) {
    voltajeFiltrado = voltajeCrudo;
    primerCiclo = false;
  } else {
    float cambio = abs(voltajeCrudo - voltajeFiltrado);
    float alpha = (cambio > 0.035) ? 0.70 : 0.06;
    voltajeFiltrado = (alpha * voltajeCrudo) + ((1.0 - alpha) * voltajeFiltrado);
  }

  float deltaVoltaje = voltajeFiltrado - voltajeTara;

  // Auto-cero en vacío para compensar histéresis de la madera
  if (abs(deltaVoltaje) < 0.020) {
    ciclosEnReposo++;
    if (ciclosEnReposo >= 4) {
      voltajeTara = (0.80 * voltajeTara) + (0.20 * voltajeFiltrado);
      deltaVoltaje = voltajeFiltrado - voltajeTara;
    }
  } else {
    ciclosEnReposo = 0;
  }

  if (abs(deltaVoltaje) < 0.008) {
    deltaVoltaje = 0.0;
  }

  //CÁLCULO DE PESO Y BLOQUEO POR ESTABILIDAD
  float pesoActual = deltaVoltaje * factorCalibracionKg;
  float pesoMostrar = 0.0;

  if (pesoActual < 3.0) {
    pesoBloqueado = false;
    contadorEstable = 0;
    sumaEstable = 0.0;
    pesoFijo = 0.0;
    pesoMostrar = 0.0;
  } else {
    if (!pesoBloqueado) {
      if (abs(pesoActual - ultimoPesoLeido) < 1.5) {
        sumaEstable += pesoActual;
        contadorEstable++;
        if (contadorEstable >= 4) {
          pesoFijo = round(sumaEstable / 4.0);
          pesoBloqueado = true;
        }
      } else {
        contadorEstable = 1;
        sumaEstable = pesoActual;
      }
      pesoMostrar = round(pesoActual);
    } else {
      if (abs(pesoActual - pesoFijo) > 5.0) {
        pesoBloqueado = false;
        contadorEstable = 0;
        sumaEstable = 0.0;
        pesoMostrar = round(pesoActual);
      } else {
        pesoMostrar = pesoFijo;
      }
    }
  }
  ultimoPesoLeido = pesoActual;

  //ACTUALIZAR PANTALLA LCD 16x2
  lcd.setCursor(0, 0);
  lcd.print("Peso: ");
  lcd.print((int)pesoMostrar);
  lcd.print(" kg");
  if (pesoBloqueado) {
    lcd.print(" FIJO   ");
  } else {
    lcd.print("        ");
  }

  lcd.setCursor(0, 1);
  lcd.print("V_out: ");
  lcd.print(voltajeFiltrado, 2);
  lcd.print(" V     ");

  //MONITOR SERIE
  Serial.print("V_out: ");
  Serial.print(voltajeFiltrado, 2);
  Serial.print(" V | ΔV: ");
  Serial.print(deltaVoltaje, 2);
  Serial.print(" V | Peso: ");
  Serial.print(pesoMostrar, 0);
  Serial.print(" kg");
  if (pesoBloqueado) Serial.print(" [FIJO]");
  Serial.println();

  delay(250);
}

// FUNCIÓN PARA ENCENDER / APAGAR LA BÁSCULA CON SWITCH FIJO (D7)
void establecerEstadoEncendido(bool encender) {
  basculaEncendida = encender;

  if (!basculaEncendida) {
    // Apaga pantalla y luz de fondo
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Apagando...");
    delay(400);
    lcd.clear();
    lcd.noBacklight();
    lcd.noDisplay();
    Serial.println(">>> BASCULA APAGADA (Modo espera)");
  } else {
    // Enciende pantalla, luz de fondo y toma el cero automáticamente
    lcd.display();
    lcd.backlight();
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Encendiendo...");
    Serial.println(">>> BASCULA ENCENDIDA");
    delay(400);
    reiniciarCero();
  }
}

// FUNCIÓN PARA REINICIAR EL CERO (TARA)
void reiniciarCero() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Tomando cero...");
  lcd.setCursor(0, 1);
  lcd.print("No toque tabla");

  Serial.println("\n>>> Tomando cero... No pise ni toque la plataforma...");
  delay(800);

  float sumaADC = 0.0;
  for (int i = 0; i < 4; i++) {
    sumaADC += leerADCEstable(NUM_MUESTRAS);
  }

  adcTara = sumaADC / 4.0;
  voltajeTara = adcTara * (V_REF_ARDUINO / 1023.0);
  voltajeFiltrado = voltajeTara;
  primerCiclo = true;
  ciclosEnReposo = 0;
  pesoBloqueado = false;
  contadorEstable = 0;
  sumaEstable = 0.0;

  Serial.print(">>> Cero listo | V_out Base: ");
  Serial.print(voltajeTara, 3);
  Serial.println(" V\n");

  lcd.clear();
}

// FUNCIÓN DE FILTRADO DE RUIDO DEL ADC (MEDIA RECORTADA)
float leerADCEstable(int n) {
  int lecturas[NUM_MUESTRAS];

  for (int i = 0; i < n; i++) {
    lecturas[i] = analogRead(PIN_SENSOR);
    delayMicroseconds(300);
  }

  for (int i = 1; i < n; i++) {
    int actual = lecturas[i];
    int j = i - 1;
    while (j >= 0 && lecturas[j] > actual) {
      lecturas[j + 1] = lecturas[j];
      j--;
    }
    lecturas[j + 1] = actual;
  }

  int recorte = n / 4;
  long sumaCentral = 0;
  int conteo = 0;

  for (int i = recorte; i < (n - recorte); i++) {
    sumaCentral += lecturas[i];
    conteo++;
  }

  return (float)sumaCentral / conteo;
}
