#include <Arduino.h>

//libraries
#include <Wire.h>                                //Enables I2C communication
#include <Adafruit_Sensor.h>
#include <Adafruit_BMP280.h>                    //Enables BMP280 communication
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WebServer.h>

//pin numbers
#define POT_PIN    34
#define FAN_PIN    25
#define OLED_MOSI   23
#define OLED_CLK   18
#define OLED_DC    16
#define OLED_CS    17
#define OLED_RST   4

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  OLED_MOSI,
  OLED_CLK,
  OLED_DC,
  OLED_RST,
  OLED_CS 
);

Adafruit_BMP280 bmp;                           // initialises the BMP280 sensor
float temperature;                             // initialises the temperature variable

//temperature reading
const int NUM_READINGS = 10;                            // number of readings to average
float readings[NUM_READINGS];                           // array to store the readings
int readIndex = 0;                                      // index of the current reading
int sampleCount = 0;                                    // number of readings taken
float averageTemperature = 0;                           // average temperature

unsigned long lastTempread = 0;                          // last time of the BMP280 reading
unsigned long lastDisplayUpdate = 0;                     // last time of the OLED display update
const unsigned long TempReadInterval = 2000;             // Reading the tempereature every 2 second
const unsigned long DisplayUpdateInterval = 500;         // Updating the display every 500ms


float getAverageTemperature() {
  float sum = 0;
  for (int i = 0; i < NUM_READINGS; i++) {
    sum += readings[i];
  }
  return sum / NUM_READINGS;
}

void setup(){

  Wire.begin();                               // starts the I2C communication

  if (bmp.begin(0x76)) {                      // starts to communicate with the BMP280 sensor at address 0x76_low
    Serial.println("BMP280 Found at 0x76");  
  } else if (bmp.begin(0x77)) {               // check if the BMP280 sensor is connected at address 0x77_high
    Serial.println("BMP280 Found at 0x77");   
  } else {
    Serial.println("BMP280  Not Found");
  }

  display.begin(
  SSD1306_SWITCHCAPVCC
  );
  // Clear Display
  display.clearDisplay();
  // Set Text Size
  display.setTextSize(1);
  // Set Text Color
  display.setTextColor(SSD1306_WHITE);
  // Update Display
  display.display();
}

void loop(){
  temperature= bmp.readTemperature();       //Read temperature in degrees Celsius from the BMP280 sensor
  Serial.print("Temperature: ");
  Serial.print(temperature);
  Serial.println(" *C");
  delay(1000);

  // Clear the display
  display.clearDisplay();
  // Move the cursor to the top-left corner
  display.setCursor(0, 0);
  // Display the label "Temp: "
  display.print("Temp: ");
  // Display the temperature value
  display.print(temperature, 1);
  // Display the temperature unit
  display.println(" *C");
  // Update the display
  display.display();
  // Wait one second
  delay(100);
}