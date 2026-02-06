/**
 * M5Stack USB-Bluetooth Mouse Proxy
 * 
 * Hardware:
 *  - M5Stack Core (Basic/Gray)
 *  - M5Stack USB Module v1.2 (MAX3421E)
 *    - Defaults: CS=5, INT=35
 * 
 * Libraries:
 *  - M5Stack
 *  - USB_Host_Shield_2.0
 *  - ESP32-BLE-Mouse
 */

#include <M5Stack.h>
#include <BleMouse.h>
#include <Usb.h>
#include <usbhub.h>
#include <hiduniversal.h>
#include <spi.h>
#include <Preferences.h>
#include <esp_wifi.h>

// --- Configuration ---
// Base Bluetooth Device Name (Appended with _1, _2, _3)
#define BASE_BLE_NAME "M5-Mouse"

// M5Stack USB Module Pin Definitions
#define MAX3421E_PIN_CS  5
#define MAX3421E_PIN_INT 35

// --- Global Objects ---
BleMouse* bleMouse = nullptr; // Dynamically allocated

// USB Host Shield Objects
USB           Usb;
HIDUniversal  HidMouse(&Usb);

// State tracking
bool isUsbConnected = false;
bool isBleConnected = false;

// Multi-Device Slot & Mode
Preferences prefs;
int currentSlot = 1; // 1, 2, 3
int parseMode = 2; 
// 0: Standard 4-byte (Btn, X, Y, Wheel)
// 1: Offset 1 byte (ID, Btn, X, Y, Wheel)
// 2: 16-bit Mouse (ID, Btn, XL, XH, YL, YH, Wheel)

// --- HID Report Parser ---
class MouseRptParser : public HIDReportParser {
public:
    void Parse(USBHID *hid, bool is_rpt_id, uint8_t len, uint8_t *buf);
};

void MouseRptParser::Parse(USBHID *hid, bool is_rpt_id, uint8_t len, uint8_t *buf) {
    if (bleMouse && bleMouse->isConnected()) {
        uint8_t btn = 0;
        int16_t x = 0;
        int16_t y = 0;
        int8_t wheel = 0;

        // MODE 2: 16-bit Mouse
        if (parseMode == 2) {
            if (len < 6) return;
            btn = buf[1];
            x = (int16_t)(buf[2] | (buf[3] << 8));
            y = (int16_t)(buf[4] | (buf[5] << 8));
            if (len > 6) wheel = (int8_t)buf[6];
            
            // Clamp
            if (x > 127) x = 127;  if (x < -127) x = -127;
            if (y > 127) y = 127;  if (y < -127) y = -127;
        } 
        // MODE 0 & 1: Standard 8-bit
        else {
            uint8_t *p = buf;
            uint8_t l = len;
            int offset = (parseMode == 1) ? 1 : 0;

            if (l > offset) {
                p += offset;
                l -= offset;
            } else { return; }

            if (l < 3) return;
            btn = p[0];
            x = (int8_t)p[1];
            y = (int8_t)p[2];
            if (l > 3) wheel = (int8_t)p[3];
        }

        static uint8_t prevBtn = 0;
        uint8_t changed = btn ^ prevBtn;
        
        if (changed) {
            if (changed & 1) { if (btn & 1) bleMouse->press(MOUSE_LEFT); else bleMouse->release(MOUSE_LEFT); }
            if (changed & 2) { if (btn & 2) bleMouse->press(MOUSE_RIGHT); else bleMouse->release(MOUSE_RIGHT); }
            if (changed & 4) { if (btn & 4) bleMouse->press(MOUSE_MIDDLE); else bleMouse->release(MOUSE_MIDDLE); }
            if (changed & 8) { if (btn & 8) bleMouse->press(MOUSE_BACK); else bleMouse->release(MOUSE_BACK); }
            if (changed & 16) { if (btn & 16) bleMouse->press(MOUSE_FORWARD); else bleMouse->release(MOUSE_FORWARD); }
            prevBtn = btn;
        }

        if (x != 0 || y != 0 || wheel != 0) {
            bleMouse->move((signed char)x, (signed char)y, wheel);
        }
    }
}

MouseRptParser Prs;

// --- Helper: MAC Address Spoofing ---
void setMacForSlot(int slot) {
    uint8_t baseMac[6];
    esp_read_mac(baseMac, ESP_MAC_BT); 
    baseMac[5] += (slot - 1);
    esp_base_mac_addr_set(baseMac);
}

// --- Setup ---
void setup() {
    M5.begin(true, true, true, true);
    Serial.flush();
    Serial.begin(115200);
    delay(500);

    M5.Power.begin();
    
    // Read Settings
    prefs.begin("m5mouse", false);
    currentSlot = prefs.getInt("slot", 1);
    if (currentSlot < 1 || currentSlot > 3) currentSlot = 1;
    parseMode = prefs.getInt("mode", 2);
    prefs.end();

    String devName = String(BASE_BLE_NAME) + "_" + String(currentSlot);

    setMacForSlot(currentSlot);

    M5.Lcd.setTextSize(2);
    M5.Lcd.setTextColor(WHITE, BLACK);
    M5.Lcd.printf("M5 Mouse (%d/3)\n", currentSlot);
    M5.Lcd.print("Mode: ");
    M5.Lcd.println(parseMode);
    M5.Lcd.println("Init...");

    // BleMouse expects std::string, so we pass c_str()
    bleMouse = new BleMouse(devName.c_str(), "M5Stack", 100);
    bleMouse->begin();
    M5.Lcd.println("BLE: " + devName);

    if (Usb.Init() == -1) {
        M5.Lcd.setTextColor(RED, BLACK);
        M5.Lcd.println("USB Init Failed!");
        while (1);
    }
    
    HidMouse.SetReportParser(0, &Prs);
    
    delay(500);
    M5.Lcd.fillScreen(BLACK);
}

// UI State Tracking
unsigned long lastUiUpdate = 0;
const unsigned long UI_UPDATE_INTERVAL = 500;
bool prevBleConnected = false;
bool prevUsbRunning = false;
int prevDisplayMode = -1;

void updateDisplay() {
    unsigned long now = millis();
    if (now - lastUiUpdate < UI_UPDATE_INTERVAL) return;
    lastUiUpdate = now;

    bool currentBleConn = bleMouse && bleMouse->isConnected();
    bool statusChanged = (currentBleConn != prevBleConnected);
    prevBleConnected = currentBleConn;

    bool currentUsbRunning = (Usb.getUsbTaskState() == USB_STATE_RUNNING);
    
    bool modeChanged = (parseMode != prevDisplayMode);
    prevDisplayMode = parseMode;

    // Force redraw periodically or on change
    if (statusChanged || modeChanged || (currentUsbRunning != prevUsbRunning) || (now % 2000 < 50)) {
        prevUsbRunning = currentUsbRunning;
        
        M5.Lcd.setCursor(0, 0);
        
        // Slot Header
        M5.Lcd.setTextSize(3);
        M5.Lcd.setTextColor(ORANGE, BLACK);
        M5.Lcd.printf("SLOT %d   \n", currentSlot);
        M5.Lcd.setTextSize(2);
        
        // BLE Status
        M5.Lcd.print("BLE: ");
        if (currentBleConn) {
            M5.Lcd.setTextColor(GREEN, BLACK);
            M5.Lcd.println("Connected  ");
        } else {
            M5.Lcd.setTextColor(RED, BLACK);
            M5.Lcd.println("Advertising");
        }
        
        // USB Status
        M5.Lcd.setTextColor(WHITE, BLACK);
        M5.Lcd.print("USB: ");
        if (currentUsbRunning) {
             M5.Lcd.setTextColor(GREEN, BLACK);
             M5.Lcd.println("OK         ");
        } else {
             M5.Lcd.setTextColor(YELLOW, BLACK);
             M5.Lcd.println("Waiting... ");
        }

        // Mode Display
        M5.Lcd.setCursor(0, 110);
        M5.Lcd.setTextColor(CYAN, BLACK);
        M5.Lcd.print("Mode: ");
        if (parseMode == 0) M5.Lcd.println("Std (8-bit)  ");
        else if (parseMode == 1) M5.Lcd.println("Std (Offset) ");
        else if (parseMode == 2) M5.Lcd.println("Hi-Res (16b) ");

        // Footer Instructions
        M5.Lcd.setCursor(0, 200);
        M5.Lcd.setTextColor(DARKGREY, BLACK);
        M5.Lcd.setTextSize(2);
        M5.Lcd.print("A=1 B=2 C=3");
    }
}

void switchSlot(int newSlot) {
    if (newSlot == currentSlot) {
        // Same slot -> Switch Mode
        parseMode++;
        if (parseMode > 2) parseMode = 0;
        
        // Save mode immediately
        prefs.begin("m5mouse", false);
        prefs.putInt("mode", parseMode);
        prefs.end();
        
        // Force display update
        M5.Lcd.fillRect(0, 110, 320, 30, BLACK); // Clear mode line
        lastUiUpdate = 0; // Trigger update
        return;
    }

    // New Slot -> Reboot
    M5.Lcd.fillScreen(BLACK);
    M5.Lcd.setCursor(20, 100);
    M5.Lcd.setTextSize(3);
    M5.Lcd.setTextColor(MAGENTA, BLACK);
    M5.Lcd.printf("Switching\n  to %d...", newSlot);
    
    prefs.begin("m5mouse", false);
    prefs.putInt("slot", newSlot);
    prefs.end();
    
    delay(500);
    ESP.restart();
}

// --- Main Loop ---

// LCD Timeout
unsigned long lastActivityTime = 0;
const unsigned long LCD_TIMEOUT = 5 * 60 * 1000; // 5 Minutes
bool isScreenOn = true;

void loop() {
    Usb.Task();
    M5.update();
    
    // Check Buttons
    bool btnA = M5.BtnA.wasPressed();
    bool btnB = M5.BtnB.wasPressed();
    bool btnC = M5.BtnC.wasPressed();

    // Interaction Handling
    if (btnA || btnB || btnC) {
        lastActivityTime = millis();
        
        if (!isScreenOn) {
            // Wake Up only - Don't perform action
            M5.Lcd.setBrightness(255);
            isScreenOn = true;
            // Force display refresh to ensure user sees status immediately
            lastUiUpdate = 0; 
            return; 
        }
    }

    // Process Actions only if Screen was already ON
    if (btnA) switchSlot(1);
    else if (btnB) switchSlot(2);
    else if (btnC) switchSlot(3);
    
    // Auto-Sleep Logic
    if (isScreenOn && (millis() - lastActivityTime > LCD_TIMEOUT)) {
        M5.Lcd.setBrightness(0);
        isScreenOn = false;
    }

    // Update UI only if screen is on
    if (isScreenOn) {
         updateDisplay();
    }
}
