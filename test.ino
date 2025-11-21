/**
 * ESP32-C3 Super Mini BLE Server Example
 * * Functionality:
 * 1. Creates a BLE Server named "ESP32C3_SuperMini".
 * 2. Exposes a Service and a Read/Write Characteristic.
 * 3. Controls the On-board LED (GPIO 8) based on data written via Bluetooth.
 * * How to test:
 * 1. Download "nRF Connect" or "LightBlue" app on your smartphone.
 * 2. Connect to "ESP32C3_SuperMini".
 * 3. Write "1" to the characteristic to turn LED ON, "0" to turn OFF.
 */

#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>

// The ESP32-C3 Super Mini usually has the built-in LED on GPIO 8
// Note: On some boards, LOW is ON, and HIGH is OFF (Active Low). 
// If your LED works in reverse, swap the LOW/HIGH values in the callback.
#define LED_PIN 3
#define BUTTON_PIN 9 // Onboard BOOT button on C3 Super Mini

// See the following for generating UUIDs:
// https://www.uuidgenerator.net/
#define SERVICE_UUID        "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define CHARACTERISTIC_UUID "beb5483e-36e1-4688-b7f5-ea07361b26a8"

// Global pointer to the server
BLEServer* pServer = NULL;
// Track connection status
bool deviceConnected = false;
bool oldDeviceConnected = false;
// Track advertising state
bool isAdvertising = false;
unsigned long advertisingStartTime = 0;
const unsigned long ADVERTISING_TIMEOUT = 30000; // 30 seconds pairing window

// Callback class for Server events (Connect/Disconnect)
class MyServerCallbacks: public BLEServerCallbacks {
    void onConnect(BLEServer* pServer) {
      deviceConnected = true;
      isAdvertising = false; // Stop the timeout timer logic
      Serial.println("Device Connected");
    };

    void onDisconnect(BLEServer* pServer) {
      deviceConnected = false;
      Serial.println("Device Disconnected. Returning to IDLE.");
    }
};

// Callback class for Characteristic events (When phone writes to ESP32)
class MyCallbacks: public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pCharacteristic) {
      String value = pCharacteristic->getValue();

      if (value.length() > 0) {
        // Convert std::string to Arduino String for easier handling
        String command = String(value.c_str());
        
        Serial.print("Received Value: ");
        Serial.println(command);
        
        // Clean up the command (remove whitespace/newlines)
        command.trim();

        // Control LED based on received text commands
        if (command.equalsIgnoreCase("on")) {
            digitalWrite(LED_PIN, HIGH);  // LED ON (Active Low for Super Mini)
            Serial.println("Command executed: LED ON");
        } else if (command.equalsIgnoreCase("off")) {
            digitalWrite(LED_PIN, LOW); // LED OFF
            Serial.println("Command executed: LED OFF");
        } else {
            Serial.println("Unknown command");
        }
      }
    }
};

void setup() {
  Serial.begin(115200);
  
  // Initialize LED pin
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW); // Start OFF (assuming active low)

  // Initialize Button pin (BOOT button is usually Active LOW)
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  Serial.println("Starting BLE work!");

  // 1. Initialize the BLE Device
  BLEDevice::init("ESP32C3_SuperMini");

  // 2. Create the BLE Server
  pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());

  // 3. Create the BLE Service
  BLEService *pService = pServer->createService(SERVICE_UUID);

  // 4. Create a BLE Characteristic
  BLECharacteristic *pCharacteristic = pService->createCharacteristic(
                                         CHARACTERISTIC_UUID,
                                         BLECharacteristic::PROPERTY_READ |
                                         BLECharacteristic::PROPERTY_WRITE
                                       );

  // Set the callback to handle writes from the phone
  pCharacteristic->setCallbacks(new MyCallbacks());

  // Set an initial value for the characteristic
  pCharacteristic->setValue("Hello World");

  // 5. Start the service
  pService->start();

  // 6. Start advertising so the phone can find it
  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->setScanResponse(true);
  // Min/Max preferred connection interval (helps with iPhone compatibility)
  pAdvertising->setMinPreferred(0x06); 
  pAdvertising->setMinPreferred(0x12);
  
  // REMOVED: BLEDevice::startAdvertising(); 
  // We now wait for the button press to start advertising
  Serial.println("Ready. Press BOOT button to enter Pairing Mode.");
}

void loop() {
  // 1. Check Button for Pairing Request (Active LOW)
  Serial.println("Button Status:");
  if (digitalRead(BUTTON_PIN) == LOW && !deviceConnected && !isAdvertising) {
    Serial.println("Button Pressed: Entering Pairing Mode (Advertising)...");
    BLEDevice::startAdvertising();
    isAdvertising = true;
    advertisingStartTime = millis();
    delay(500); // Simple debounce
  }

  // 2. Handle Advertising Timeout
  if (isAdvertising && !deviceConnected) {
    if (millis() - advertisingStartTime > ADVERTISING_TIMEOUT) {
      Serial.println("Pairing Timeout. Stopping Advertising. IDLE.");
      BLEDevice::getAdvertising()->stop();
      isAdvertising = false;
    }
  }

  // 3. Handle Disconnection cleanup
  if (!deviceConnected && oldDeviceConnected) {
      delay(500); // Give the bluetooth stack the chance to get things ready
      // We do NOT restart advertising automatically anymore
      oldDeviceConnected = deviceConnected;
  }
  
  // 4. Handle new connection
  if (deviceConnected && !oldDeviceConnected) {
      oldDeviceConnected = deviceConnected;
      Serial.println("Connected!");
  }
  
  delay(100); // Small delay to allow CPU to idle
}