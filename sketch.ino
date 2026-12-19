#include <Wire.h>
#include <LiquidCrystal_I2C.h>
LiquidCrystal_I2C lcd(0x27, 16, 2);

const int BTN = 2, LED_G = 8, LED_R = 9, BUZ = 10;
const unsigned long TS = 4;          
int mode = 0;                        
unsigned long nextSample = 0, beatStart = 0, beatLen = 800;
unsigned long lastR = 0, lastLcd = 0, lastBtn = 0;
bool above = false;
unsigned long rr[8]; int rrN = 0;
const char* label = "WAIT";

float g(float t, float c, float a, float w) {
  return a * expf(-(t - c) * (t - c) / (2 * w * w));
}

// Pot on A0 sets the heart rate (30-150 bpm)
int bpm() { return map(analogRead(A0), 0, 1023, 30, 150); }

// Synthetic ECG: stands in for the AD8232 output
float ecg(unsigned long now) {
  if (now - beatStart >= beatLen) {            
    beatStart = now;
    unsigned long b = 60000UL / bpm();
    if (mode == 0) beatLen = b;                          // regular
    else beatLen = random(b * 6 / 10, b * 14 / 10);      // irregular
  }
  float t = (now - beatStart) / 1000.0;
  return g(t,.10,.15,.025) + g(t,.19,-.12,.010) + g(t,.20,1.0,.012)
       + g(t,.21,-.20,.010) + g(t,.38,.30,.050);
}

void classify() {
  if (rrN < 4) return;
  float sum = 0, mad = 0;
  for (int i = 0; i < rrN; i++) sum += rr[i];
  float mean = sum / rrN;
  for (int i = 1; i < rrN; i++) mad += abs((long)rr[i] - (long)rr[i-1]);
  mad /= (rrN - 1);
  float hr = 60000.0 / mean;
  if (mad / mean > 0.15) label = "IRREGULAR";
  else if (hr < 60) label = "BRADYCARDIA";
  else if (hr > 100) label = "TACHYCARDIA";
  else label = "NORMAL";
}

void onR(unsigned long now) {
  if (lastR) {
    if (rrN == 8) { for (int i = 1; i < 8; i++) rr[i-1] = rr[i]; rrN = 7; }
    rr[rrN++] = now - lastR;
    classify();
  }
  lastR = now;
}

void setup() {
  Serial.begin(115200);
  pinMode(BTN, INPUT_PULLUP);
  pinMode(LED_G, OUTPUT); pinMode(LED_R, OUTPUT); pinMode(BUZ, OUTPUT);
  lcd.init(); lcd.backlight();
  randomSeed(analogRead(A1));
}

void loop() {
  unsigned long now = millis();

  if (!digitalRead(BTN) && now - lastBtn > 300) {   
    lastBtn = now; mode = (mode + 1) % 2;
    rrN = 0; lastR = 0; label = "WAIT";
  }

  if (now >= nextSample) {
    nextSample = now + TS;
    float x = ecg(now);               // physical: analogRead(A0)/1023.0
    Serial.println(x);
    if (x > 0.5 && !above) { above = true; onR(now); }
    if (x < 0.3) above = false;
  }

  if (now - lastLcd > 1000) {
    lastLcd = now;
    float hr = 0;
    if (rrN) { float s = 0; for (int i = 0; i < rrN; i++) s += rr[i]; hr = 60000.0 * rrN / s; }
    lcd.clear();
    lcd.print("HR:"); lcd.print((int)hr); lcd.print(" bpm");
    lcd.setCursor(0, 1); lcd.print(label);
    bool ok = !strcmp(label, "NORMAL") || !strcmp(label, "WAIT");
    digitalWrite(LED_G, ok); digitalWrite(LED_R, !ok);
    if (!ok) tone(BUZ, 1000, 150);
  }
}
