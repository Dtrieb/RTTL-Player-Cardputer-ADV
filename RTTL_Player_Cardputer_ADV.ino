#include <M5Cardputer.h>
#include <M5Unified.h>
#include <SD.h>
#include <SPI.h>
#include <vector>
#include <algorithm>

#define SD_CS   12
#define SD_MOSI 14
#define SD_MISO 39
#define SD_SCLK 40

std::vector<String> fileList;
int selectedIndex = 0;
int displayOffset = 0;
const int maxVisible = 5;
const char* rttlDir = "/RTTL";

// Variablen für die eigene Tasten-Entprellung
bool lastUpState = false;
bool lastDownState = false;
bool lastEnterState = false;

void drawProgressBar(int current, int total) {
    int x = 20, y = 110, w = 200, h = 8;
    float progress = (float)current / (float)total;
    if (progress > 1.0) progress = 1.0;
    M5.Lcd.drawRect(x, y, w, h, WHITE);
    M5.Lcd.fillRect(x + 2, y + 2, (w - 4) * progress, h - 4, GREEN);
}

void playRTTTL(const char *p) {
    const uint16_t notes[] = { 0, 262, 277, 294, 311, 330, 349, 370, 392, 415, 440, 466, 494 };
    int default_dur = 4, default_oct = 6, bpm = 63;
    int fullLen = strlen(p);
    const char *orig_p = p;
    
    while (*p && *p != ':') p++; if (*p == ':') p++;
    while (*p && *p != ':') {
        char c = *p++;
        if (c == 'd') { p++; int n=0; while(isdigit(*p)) n=(n*10)+(*p++-'0'); default_dur=n; }
        else if (c == 'o') { p++; int n=0; while(isdigit(*p)) n=(n*10)+(*p++-'0'); default_oct=n; }
        else if (c == 'b') { p++; int n=0; while(isdigit(*p)) n=(n*10)+(*p++-'0'); bpm=n; }
        while (*p == ',') p++;
    }
    if (*p == ':') p++;

    M5.Lcd.fillScreen(BLACK);
    M5.Lcd.setTextColor(GREEN);
    M5.Lcd.setCursor(10, 10);
    M5.Lcd.println("Spiele...");
    M5.Lcd.setTextColor(WHITE);
    M5.Lcd.setCursor(10, 30);
    M5.Lcd.println("Pfeile: Tempo");
    M5.Lcd.setCursor(10, 45);
    M5.Lcd.println("Backspace: Stop");

    while (*p) {
        M5Cardputer.update();
        if (M5Cardputer.Keyboard.isKeyPressed(';')) { bpm += 5; if (bpm > 500) bpm = 500; }
        if (M5Cardputer.Keyboard.isKeyPressed('.')) { bpm -= 5; if (bpm < 30) bpm = 30; }

        M5.Lcd.setCursor(10, 80);
        M5.Lcd.setTextColor(CYAN, BLACK);
        M5.Lcd.printf("Tempo: %d BPM  ", bpm);
        drawProgressBar(p - orig_p, fullLen);

        long wholenote = (60 * 1000L / bpm) * 4;
        int num = 0;
        while(isdigit(*p)) num = (num * 10) + (*p++ - '0');
        long duration = (num > 0) ? (wholenote / num) : (wholenote / default_dur);

        byte note = 0;
        switch (*p) {
            case 'c': note = 1; break; case 'd': note = 3; break; case 'e': note = 5; break; case 'f': note = 6; break;
            case 'g': note = 8; break; case 'a': note = 10; break; case 'b': note = 12; break; case 'p': note = 0; break;
        }
        p++;
        if (*p == '#') { note++; p++; }
        if (*p == '.') { duration += duration / 2; p++; }
        int scale = (isdigit(*p)) ? (*p++ - '0') : default_oct;
        while (*p == ',') p++;

        if (note) {
            float freq = notes[note] * pow(2, scale - 4);
            M5.Speaker.tone(freq, duration * 0.9);
            delay(duration);
        } else {
            delay(duration);
        }
        if (M5Cardputer.Keyboard.isKeyPressed(KEY_BACKSPACE)) break;
    }
    M5.Speaker.stop();
}

void drawMenu() {
    M5.Lcd.fillScreen(BLACK);
    M5.Lcd.setCursor(0, 0);
    M5.Lcd.setTextColor(YELLOW);
    M5.Lcd.println("  --- RTTTL SD PLAYER ---");
    M5.Lcd.setTextColor(LIGHTGREY);
    M5.Lcd.printf("  Songs: %d\n", fileList.size());
    M5.Lcd.drawFastHLine(0, 26, 240, DARKGREY);
    
    if (fileList.empty()) {
        M5.Lcd.setTextColor(RED);
        M5.Lcd.println("\n  Keine Dateien!");
        return;
    }

    for (int i = 0; i < maxVisible; i++) {
        int itemIndex = displayOffset + i;
        if (itemIndex >= (int)fileList.size()) break;
        int yPos = 32 + (i * 16);
        if (itemIndex == selectedIndex) {
            M5.Lcd.fillRect(0, yPos - 2, 240, 15, CYAN);
            M5.Lcd.setTextColor(BLACK);
        } else {
            M5.Lcd.setTextColor(WHITE);
        }
        M5.Lcd.setCursor(5, yPos);
        M5.Lcd.println(fileList[itemIndex]);
    }
    M5.Lcd.setTextColor(DARKGREY);
    M5.Lcd.setCursor(5, 120);
    M5.Lcd.printf("Song %d von %d", selectedIndex + 1, fileList.size());
}

void updateFileList() {
    fileList.clear();
    if (!SD.exists(rttlDir)) SD.mkdir(rttlDir);
    File root = SD.open(rttlDir);
    if (!root) return;
    File file = root.openNextFile();
    while (file) {
        if (!file.isDirectory()) {
            String n = String(file.name());
            String nLow = n; 
            nLow.toLowerCase(); // Korrektur: Erst umwandeln...
            if (nLow.endsWith(".txt") || nLow.endsWith(".rttl")) { // ...dann prüfen
                fileList.push_back(n);
            }
        }
        file = root.openNextFile();
    }
    root.close();
    std::sort(fileList.begin(), fileList.end());
}

void setup() {
    auto cfg = M5.config();
    M5Cardputer.begin(cfg);
    M5.Lcd.setRotation(1);
    M5.Speaker.setVolume(120);
    SPI.begin(SD_SCLK, SD_MISO, SD_MOSI, SD_CS);
    if (!SD.begin(SD_CS, SPI, 20000000)) {
        M5.Lcd.println("SD FEHLER!");
        while(1);
    }
    updateFileList();
    drawMenu();
}

void loop() {
    M5Cardputer.update();
    bool changed = false;

    // Eigene "wasPressed" Logik
    bool currentUp = M5Cardputer.Keyboard.isKeyPressed(';');
    bool currentDown = M5Cardputer.Keyboard.isKeyPressed('.');
    bool currentEnter = M5Cardputer.Keyboard.isKeyPressed(KEY_ENTER);

    if (currentUp && !lastUpState) { // Nur beim ersten Drücken
        if (selectedIndex > 0) {
            selectedIndex--;
            if (selectedIndex < displayOffset) displayOffset = selectedIndex;
            changed = true;
        }
    }
    if (currentDown && !lastDownState) {
        if (selectedIndex < (int)fileList.size() - 1) {
            selectedIndex++;
            if (selectedIndex >= displayOffset + maxVisible) displayOffset = selectedIndex - maxVisible + 1;
            changed = true;
        }
    }
    if (currentEnter && !lastEnterState && !fileList.empty()) {
        File f = SD.open(String(rttlDir) + "/" + fileList[selectedIndex]);
        if (f) {
            String content = f.readString();
            f.close();
            playRTTTL(content.c_str());
            drawMenu();
        }
    }

    lastUpState = currentUp;
    lastDownState = currentDown;
    lastEnterState = currentEnter;

    if (changed) drawMenu();
}
