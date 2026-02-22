/*
 * ============================================
 * DÉCODEUR MORSE CW - Arduino Nano
 * ============================================
 * Écran : LCD 20x4 I2C
 * Entrée signal : Pin D5 (niveau logique)
 * Détection automatique de la vitesse
 * 
 * ON4PVC - 2026
 * ============================================
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ============================================
// CONFIGURATION
// ============================================

#define LCD_ADDRESS 0x27
#define CW_PIN 5
#define SIGNAL_ACTIVE HIGH
#define MIN_PULSE_MS 15
#define INITIAL_DOT_MS 80

// Nombre de lignes pour le texte (ligne 3 = morse/WPM)
#define TEXT_LINES 3

// ============================================
// CARACTÈRES PERSONNALISÉS
// ============================================

byte charAntenna[8] = {
  0b00100,
  0b01110,
  0b10101,
  0b00100,
  0b00100,
  0b00100,
  0b00100,
  0b00100
};

byte charWave1[8] = {
  0b00000,
  0b00000,
  0b00001,
  0b00010,
  0b00010,
  0b00001,
  0b00000,
  0b00000
};

byte charWave2[8] = {
  0b00000,
  0b00001,
  0b00010,
  0b00100,
  0b00100,
  0b00010,
  0b00001,
  0b00000
};

byte charDot[8] = {
  0b00000,
  0b00000,
  0b01110,
  0b01110,
  0b01110,
  0b00000,
  0b00000,
  0b00000
};

byte charDash[8] = {
  0b00000,
  0b00000,
  0b11111,
  0b11111,
  0b11111,
  0b00000,
  0b00000,
  0b00000
};

byte charCornerTL[8] = {
  0b11111,
  0b10000,
  0b10000,
  0b10000,
  0b10000,
  0b10000,
  0b10000,
  0b10000
};

byte charCornerTR[8] = {
  0b11111,
  0b00001,
  0b00001,
  0b00001,
  0b00001,
  0b00001,
  0b00001,
  0b00001
};

byte charCornerB[8] = {
  0b10001,
  0b10001,
  0b10001,
  0b10001,
  0b10001,
  0b10001,
  0b10001,
  0b11111
};

// ============================================
// OBJETS ET VARIABLES GLOBALES
// ============================================

LiquidCrystal_I2C lcd(LCD_ADDRESS, 20, 4);

unsigned long signalStart = 0;
unsigned long signalEnd = 0;
unsigned long lastSignalEnd = 0;

unsigned int dotLength = INITIAL_DOT_MS;
unsigned int dashThreshold;
unsigned int letterGapThreshold;
unsigned int wordGapThreshold;

bool currentState = false;
bool previousState = false;
bool signalActive = false;

String morseBuffer = "";

// Position curseur LCD - lignes 0, 1, 2 pour le texte
int lcdCol = 0;
int lcdRow = 0;

// Buffer pour les 3 lignes de texte (ligne 3 réservée pour morse/WPM)
String lcdLines[TEXT_LINES] = {"", "", ""};

// ============================================
// TABLE DE DÉCODAGE MORSE
// ============================================

struct MorseCode {
  const char* code;
  char character;
};

const MorseCode morseTable[] = {
  {".-", 'A'},     {"-...", 'B'},   {"-.-.", 'C'},   {"-..", 'D'},
  {".", 'E'},      {"..-.", 'F'},   {"--.", 'G'},    {"....", 'H'},
  {"..", 'I'},     {".---", 'J'},   {"-.-", 'K'},    {".-..", 'L'},
  {"--", 'M'},     {"-.", 'N'},     {"---", 'O'},    {".--.", 'P'},
  {"--.-", 'Q'},   {".-.", 'R'},    {"...", 'S'},    {"-", 'T'},
  {"..-", 'U'},    {"...-", 'V'},   {".--", 'W'},    {"-..-", 'X'},
  {"-.--", 'Y'},   {"--..", 'Z'},
  {"-----", '0'}, {".----", '1'}, {"..---", '2'}, {"...--", '3'},
  {"....-", '4'}, {".....", '5'}, {"-....", '6'}, {"--...", '7'},
  {"---..", '8'}, {"----.", '9'},
  {".-.-.-", '.'}, {"--..--", ','}, {"..--..", '?'}, {".----.", '\''},
  {"-.-.--", '!'}, {"-..-.", '/'},  {"-.--.", '('},  {"-.--.-", ')'},
  {".-...", '&'},  {"---...", ':'}, {"-.-.-.", ';'}, {"-...-", '='},
  {".-.-.", '+'},  {"-....-", '-'}, {"..--.-", '_'}, {".-..-.", '"'},
  {".--.-.", '@'}, {"...-..-", '$'}
};

const int morseTableSize = sizeof(morseTable) / sizeof(morseTable[0]);

// ============================================
// FONCTIONS ÉCRAN DE DÉMARRAGE
// ============================================

void createCustomChars() {
  lcd.createChar(0, charAntenna);
  lcd.createChar(1, charWave1);
  lcd.createChar(2, charWave2);
  lcd.createChar(3, charDot);
  lcd.createChar(4, charDash);
  lcd.createChar(5, charCornerTL);
  lcd.createChar(6, charCornerTR);
  lcd.createChar(7, charCornerB);
}

void animateWaves() {
  for (int i = 0; i < 3; i++) {
    lcd.setCursor(8, 1);
    lcd.write(1);
    lcd.setCursor(11, 1);
    lcd.write(1);
    delay(150);
    
    lcd.setCursor(8, 1);
    lcd.write(2);
    lcd.setCursor(11, 1);
    lcd.write(2);
    delay(150);
  }
}

void typeMorseEffect(const char* text, int col, int row, int delayMs) {
  lcd.setCursor(col, row);
  for (int i = 0; text[i] != '\0'; i++) {
    lcd.print(text[i]);
    delay(delayMs);
  }
}

void showSplashScreen() {
  lcd.clear();
  
  // Ligne du haut
  lcd.setCursor(0, 0);
  lcd.write(5);
  for (int i = 0; i < 18; i++) {
    lcd.print("-");
    delay(30);
  }
  lcd.write(6);
  
  // Côtés
  for (int row = 1; row <= 2; row++) {
    lcd.setCursor(0, row);
    lcd.print("|");
    lcd.setCursor(19, row);
    lcd.print("|");
  }
  
  // Ligne du bas
  lcd.setCursor(0, 3);
  lcd.write(7);
  for (int i = 0; i < 18; i++) {
    lcd.print("-");
    delay(30);
  }
  lcd.write(7);
  
  delay(200);
  
  lcd.setCursor(5, 0);
  delay(100);
  typeMorseEffect("CW DECODER", 5, 0, 60);
  
  delay(300);
  
  lcd.setCursor(9, 1);
  lcd.write(0);
  lcd.setCursor(10, 1);
  lcd.write(0);
  
  delay(200);
  
  animateWaves();
  
  lcd.setCursor(2, 1);
  lcd.print("                ");
  
  delay(200);
  
  lcd.setCursor(3, 1);
  lcd.write(4);
  lcd.print(" ");
  
  typeMorseEffect("ON4PVC", 5, 1, 100);
  
  lcd.print(" ");
  lcd.write(4);
  
  delay(300);
  
  lcd.setCursor(7, 2);
  typeMorseEffect("< 2026 >", 6, 2, 80);
  
  delay(400);
  
  lcd.setCursor(2, 3);
  lcd.print(" ");
  lcd.write(4); lcd.write(3); lcd.write(4); lcd.write(3);
  lcd.print(" ");
  lcd.write(4); lcd.write(4); lcd.write(3); lcd.write(4);
  lcd.print("  73! ");
  
  delay(2000);
  
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("####################");
  lcd.setCursor(0, 1);
  lcd.print("#   DECODEUR CW    #");
  lcd.setCursor(0, 2);
  lcd.print("#     ON4PVC       #");
  lcd.setCursor(0, 3);
  lcd.print("####################");
  
  delay(1500);
  
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.write(0);
  lcd.print(" Signal: Pin D5");
  
  lcd.setCursor(0, 1);
  lcd.print("--------------------");
  
  lcd.setCursor(0, 2);
  lcd.print("En attente CW...");
  
  lcd.setCursor(0, 3);
  lcd.write(3); lcd.write(4); lcd.write(3);
  lcd.print("             ");
  
  for (int i = 3; i > 0; i--) {
    lcd.setCursor(18, 2);
    lcd.print(i);
    lcd.print(" ");
    delay(700);
  }
  
  lcd.setCursor(14, 2);
  lcd.print("GO!");
  delay(500);
}

// ============================================
// FONCTIONS DÉCODEUR
// ============================================

void updateThresholds() {
  dashThreshold = dotLength * 2;
  letterGapThreshold = dotLength * 2;
  wordGapThreshold = dotLength * 5;
}

char decodeMorse(String code) {
  for (int i = 0; i < morseTableSize; i++) {
    if (code.equals(morseTable[i].code)) {
      return morseTable[i].character;
    }
  }
  return '?';
}

void adaptSpeed(unsigned long duration) {
  unsigned int newDot;
  
  if (duration < dashThreshold) {
    newDot = duration;
  } else {
    newDot = duration / 3;
  }
  
  dotLength = (dotLength * 3 + newDot) / 4;
  
  if (dotLength < 20) dotLength = 20;
  if (dotLength > 250) dotLength = 250;
  
  updateThresholds();
}

// ============================================
// FONCTIONS D'AFFICHAGE CORRIGÉES
// ============================================

// Faire défiler les 3 lignes de texte vers le haut
void scrollLcdUp() {
  // Décaler les lignes de texte
  lcdLines[0] = lcdLines[1];
  lcdLines[1] = lcdLines[2];
  lcdLines[2] = "";
  
  // Réafficher les 3 lignes de texte
  for (int i = 0; i < TEXT_LINES; i++) {
    lcd.setCursor(0, i);
    // Effacer toute la ligne d'abord
    lcd.print("                    ");
    lcd.setCursor(0, i);
    lcd.print(lcdLines[i]);
  }
  
  // Rester sur la ligne 2 (dernière ligne de texte)
  lcdRow = 2;
  lcdCol = 0;
}

// Afficher un caractère avec gestion du défilement
void printChar(char c) {
  // Gestion du retour à la ligne
  if (c == '\n') {
    lcdCol = 0;
    lcdRow++;
    if (lcdRow >= TEXT_LINES) {
      scrollLcdUp();
    }
    return;
  }
  
  // Si on dépasse la largeur, passer à la ligne suivante
  if (lcdCol >= 20) {
    lcdCol = 0;
    lcdRow++;
    if (lcdRow >= TEXT_LINES) {
      scrollLcdUp();
    }
  }
  
  // S'assurer que le buffer de ligne est assez long
  while ((int)lcdLines[lcdRow].length() < lcdCol) {
    lcdLines[lcdRow] += ' ';
  }
  
  // Ajouter ou remplacer le caractère
  if ((int)lcdLines[lcdRow].length() == lcdCol) {
    lcdLines[lcdRow] += c;
  } else {
    lcdLines[lcdRow].setCharAt(lcdCol, c);
  }
  
  // Afficher immédiatement sur le LCD
  lcd.setCursor(lcdCol, lcdRow);
  lcd.print(c);
  
  lcdCol++;
}

// Afficher un espace entre les mots
void printSpace() {
  if (lcdCol > 0) {
    // Vérifier si le dernier caractère n'est pas déjà un espace
    if (lcdLines[lcdRow].length() > 0 && 
        lcdLines[lcdRow].charAt(lcdLines[lcdRow].length() - 1) != ' ') {
      printChar(' ');
    }
  }
}

// Afficher le buffer morse en cours (ligne 3)
void showMorseBuffer() {
  lcd.setCursor(0, 3);
  // Effacer seulement la partie morse (laisser WPM à droite)
  lcd.print("            ");
  lcd.setCursor(0, 3);
  
  // Limiter l'affichage à 12 caractères max
  if (morseBuffer.length() <= 12) {
    lcd.print(morseBuffer);
  } else {
    lcd.print(morseBuffer.substring(morseBuffer.length() - 12));
  }
}

// Afficher la vitesse WPM (ligne 3, à droite)
void showSpeed() {
  int wpm = 1200 / dotLength;
  lcd.setCursor(13, 3);
  if (wpm < 10) {
    lcd.print(" ");
  }
  lcd.print(wpm);
  lcd.print(" WPM");
}

// Effacer la ligne morse après décodage
void clearMorseLine() {
  lcd.setCursor(0, 3);
  lcd.print("            ");
}

// ============================================
// FONCTIONS DE TRAITEMENT
// ============================================

void processElement(unsigned long duration) {
  if (duration < MIN_PULSE_MS) return;
  
  adaptSpeed(duration);
  
  if (duration < dashThreshold) {
    morseBuffer += ".";
  } else {
    morseBuffer += "-";
  }
  
  showMorseBuffer();
  showSpeed();
}

void processLetter() {
  if (morseBuffer.length() > 0) {
    char decoded = decodeMorse(morseBuffer);
    printChar(decoded);
    morseBuffer = "";
    clearMorseLine();
    showSpeed();
  }
}

void processWordGap() {
  processLetter();
  printSpace();
}

// ============================================
// SETUP
// ============================================

void setup() {
  pinMode(CW_PIN, INPUT);
  
  Wire.begin();
  lcd.begin();
  lcd.backlight();
  lcd.clear();
  
  createCustomChars();
  showSplashScreen();
  
  updateThresholds();
  
  // Préparer l'écran pour le décodage
  lcd.clear();
  lcdCol = 0;
  lcdRow = 0;
  
  for (int i = 0; i < TEXT_LINES; i++) {
    lcdLines[i] = "";
  }
  
  // Afficher la ligne de statut initiale
  showSpeed();
}

// ============================================
// LOOP
// ============================================

void loop() {
  unsigned long currentTime = millis();
  
  currentState = (digitalRead(CW_PIN) == SIGNAL_ACTIVE);
  
  // Front montant - début du signal
  if (currentState && !previousState) {
    signalStart = currentTime;
    signalActive = true;
    
    if (lastSignalEnd > 0) {
      unsigned long gap = currentTime - lastSignalEnd;
      
      if (gap > wordGapThreshold) {
        processWordGap();
      }
      else if (gap > letterGapThreshold) {
        processLetter();
      }
    }
  }
  
  // Front descendant - fin du signal
  if (!currentState && previousState) {
    signalEnd = currentTime;
    unsigned long duration = signalEnd - signalStart;
    
    processElement(duration);
    
    lastSignalEnd = signalEnd;
    signalActive = false;
  }
  
  // Timeout - traiter le buffer si silence prolongé
  if (!signalActive && lastSignalEnd > 0 && morseBuffer.length() > 0) {
    unsigned long silence = currentTime - lastSignalEnd;
    
    if (silence > wordGapThreshold) {
      processWordGap();
    }
    else if (silence > letterGapThreshold) {
      processLetter();
    }
  }
  
  previousState = currentState;
  
  delayMicroseconds(200);
}
