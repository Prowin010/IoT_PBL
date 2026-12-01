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
const int NUM_SAMPLES = 10;                            // number of readings to average
float samples[NUM_SAMPLES];                           // array to store the readings
int readIndex = 0;                                      // index of the current reading
int sampleCount = 0;                                    // number of readings taken
float averageTemperature = 0;                           // average temperature

unsigned long lastTempRead = 0;                          // last time of the BMP280 reading
unsigned long lastDisplayUpdate = 0;                     // last time of the OLED display update
const unsigned long TempReadInterval = 2000;             // Reading the tempereature every 2 second
const unsigned long DisplayUpdateInterval = 500;         // Updating the display every 500ms


float getAverageTemperature() {                         //average temperature value stored (lab 11)
  float sum = 0;
  for (int i = 0; i < NUM_SAMPLES; i++) {
    sum += samples[i];
  }
  return sum / NUM_SAMPLES;
}

void readTemperature()
{
  float temperature = bmp.readTemperature(); // read the temperature in °C (from lab7)
  samples[readIndex] = temperature;     // stores the value at the current position in the array
  readIndex++;                          // moves to the next position
  if (readIndex >= NUM_SAMPLES)         // if we passed the last position (9)
  {
    readIndex = 0;                      // go back to the start: the oldest reading gets replaced
  }

  if (sampleCount < NUM_SAMPLES)          // 
  {
    sampleCount++;                        // count one more stored reading
  }
  averageTemperature = getAverageTemperature();             // calculate the new average

  Serial.print("Temperature: ");          // print the new reading and the average (Lab 7, Part V)
  Serial.print(temperature);
  Serial.print(" C   Average of ");
  Serial.print(sampleCount);
  Serial.print(": ");
  Serial.print(averageTemperature, 1);
  Serial.println(" C");

}

void updateScreen()
{
  display.clearDisplay();                     // erase everything
  display.setTextSize(1);                     // small text
  display.setTextColor(SSD1306_WHITE);        // white text

  display.setCursor(0, 0);                    // top-left corner
  display.println("Study Room Station");      // title
  display.drawLine(0, 10, 127, 10, SSD1306_WHITE); // line under the title (Lab 8, Part V)

  display.setCursor(0, 16);                   // move below the line
  display.print("Temp: ");
  display.print(averageTemperature, 1);              // average temperature with 1 decimal
  display.println(" C");

  display.print("Readings: ");
  display.print(sampleCount);                 // how many readings are in the average
  display.println("/10");

  display.display();                          // show everything on the screen (Lab 8)
}



void setup(){
  Serial.begin(115200);                           // starts the serial communication at 115200 baud rate

    // Shared SPI bus
  pinMode(OLED_CS, OUTPUT);               // OLED chip select is an output
  digitalWrite(OLED_CS, HIGH);            // OLED not selected


  SPI.begin();                            // start SPI on GPIO 18 (SCK), 19 (MISO), 23 (MOSI) (Lab 9)

  // OLED code (Lab 8)
  display.begin(SSD1306_SWITCHCAPVCC);    // start the OLED
  display.clearDisplay();                 // erase the screen
  display.setTextSize(1);                 // small text
  display.setTextColor(SSD1306_WHITE);    // white text
  display.setCursor(0, 0);                // top-left corner
  display.display();                      // show it

  Wire.begin();                               // starts the I2C communication

  if (bmp.begin(0x76)) {                      // starts to communicate with the BMP280 sensor at address 0x76_low
    Serial.println("BMP280 Found at 0x76");  
  } else if (bmp.begin(0x77)) {               // check if the BMP280 sensor is connected at address 0x77_high
    Serial.println("BMP280 Found at 0x77");   
  } else {
    Serial.println("BMP280  Not Found");
  }

  readTemperature();
  lastTempRead = millis();                // start the 2 s timer now (Lab 10)
}

void loop(){
  temperature= bmp.readTemperature();       //Read temperature in degrees Celsius from the BMP280 sensor
  Serial.print("Temperature: ");
  Serial.print(temperature);
  Serial.println(" *C");
  delay(1000);

  // Timer: read the BMP280 every 2 s (Lab 10, "Time Passed")
  if (millis() - lastTempRead >= TempReadInterval)
  {
    lastTempRead = millis();              // remember when this reading happened
    readTemperature();                    // read and update the average
  }

  // Timer: update the OLED every 500 ms
  if (millis() - lastDisplayUpdate >= DisplayUpdateInterval)
  {
    lastDisplayUpdate = millis();          // remember when the screen was updated
    updateScreen();                       // redraw the OLED
  }
}
