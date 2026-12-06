#include <Arduino.h>

//libraries
#include <Wire.h>                                //Enables I2C communication
#include <Adafruit_Sensor.h>                      // for the BMP280 sensor
#include <Adafruit_BMP280.h>                    //Enables BMP280 communication
#include <SPI.h>                                //SPI bus library for the OLED, RFID and SD card
#include <Adafruit_GFX.h>                     // text and graphics library for the OLED
#include <Adafruit_SSD1306.h>               // OLED library for the SSD1306 OLED display
#include <WiFi.h>                                 //WiFi library for the ESP32
#include <WebServer.h>                  //Web server library for the ESP32
#include <ArduinoJson.h>                       //JSON library for the ESP32

//pin numbers
#define POT_PIN    34
#define FAN_PIN    25
#define OLED_DC    16
#define OLED_CS    17
#define OLED_RST   4
#define RFID_CS    5
#define SD_CS      13

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

Adafruit_SSD1306 display(          // OLED on the shared hardware SPI bus 
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &SPI,
  OLED_DC,
  OLED_RST,
  OLED_CS 
);    

Adafruit_BMP280 bmp;                           // initialises the BMP280 sensor
float temperature;                             // initialises the temperature variable (lab7)

//temperature reading (inspired from lab11)
const int NUM_SAMPLES = 10;                            // number of readings to average
float samples[NUM_SAMPLES];                           // array to store the readings
int readIndex = 0;                                      // index of the current reading
int sampleCount = 0;                                    // number of readings taken
float averageTemperature = 0;                           // average temperature

//timers
unsigned long lastTempRead = 0;                          // last time of the BMP280 reading
unsigned long lastDisplayUpdate = 0;                     // last time of the OLED display update
const unsigned long TempReadInterval = 2000;             // Reading the temperature every 2 second
const unsigned long DisplayUpdateInterval = 500;         // Updating the display every 500ms

//PWM for the fan
const int PWM_FREQ = 5000;                         //PWM frequency for the fan  
const int PWM_RES = 8;                             //PWM resolution for the fan (8 bits = 0-255)
const int MIN_DUTY = 15;                            // minimum duty cycle for the fan to start spinning

//status byte
byte statusByte = 0;                                   // status byte to store the status of the system (Lab 2 and 3)
const byte Occupied_mask = 0b00000001;                            // bit 0: occupied (1) or not (0)
const byte TooHot_mask = 0b00000010;                            // bit 1: too hot (1) or not (0)
const byte help_mask = 0b00000100;                            // bit 2: help (1) or not (0)

//Set point (temperature) and fan
float setPoint = 0;                                     // set point for the fan
int fanDuty = 0;                                           // PWM duty cycle for the fan (0-255)
int fanLevel = 0;                                         // fan level in percentage (0-100%)

//wifi and web server (lab 7)
const char* ssid = "StudyRoom__";                          // WiFi SSID
const char* password = "123456789";                   // WiFi password
WebServer server(80);                                 // create a web server on port 80


float getAverageTemperature() {                         //average temperature of the stored values (lab 11)
  float sum = 0;
  for (int i = 0; i < sampleCount; i++) {               //only the readings stored so far
    sum += samples[i];
  }
  return sum / sampleCount;                             // divide by how many readings we have to get the average
}

void readTemperature()
{
  temperature = bmp.readTemperature(); // read the temperature in °C (from lab7) (read the average in serial print -inspired from lab11)
  samples[readIndex] = temperature;     // stores the value at the current position in the array
  readIndex++;                          // moves to the next position
  if (readIndex >= NUM_SAMPLES)         // if we passed the last position (9)
  {
    readIndex = 0;                      // go back to the start: the oldest reading gets replaced
  }

  if (sampleCount < NUM_SAMPLES)          // The sample count isnt full yet, so we can increment it (Lab 11)
  {
    sampleCount++;                        // count one more stored reading
  }
  averageTemperature = getAverageTemperature();             // calculate the new average

  Serial.print("Temperature: ");          // print the new reading and the average (Lab 7)
  Serial.print(temperature);
  Serial.println(" C");
  Serial.print("Average of ");
  Serial.print(sampleCount);
  Serial.print(": ");
  Serial.print(averageTemperature, 1);
  Serial.println(" C");
}

void readSetPoint() {                          // read the set point value from the potentiometer and turn it into a temperature set point (18 to 30 degree Celsius) (Lab 12)
  int potValue = analogRead(POT_PIN);      // read the potentiometer value (0-4095)
  int setpointValue = map(potValue, 0, 4095, 36, 60); // map the potentiometer value (0-4095) to a temperature range (36-60)
  setPoint = setpointValue / 2.0;           // divide by 2 to get the temperature in degree Celsius (18-30)

}

void updateHot() {                              // check if the average temperature is higher than the set point and update the status byte (masks-or,and,not --> lab 2 and 3)
  if (averageTemperature > setPoint) {          // if the average temperature is higher than the set point, set bit 1
    statusByte = statusByte | TooHot_mask;              // set the too hot bit to 1
  } else if (averageTemperature < setPoint - 0.5) {          // if the temp is at least 0.5 degree lower than the set point, clear bit 1)
    statusByte = statusByte & ~TooHot_mask;             // set the too hot bit to 0
  }
}

void updateFan() {                                  //fans runs when it is occupied and the average temperature is higher than the set point
  if ((statusByte & Occupied_mask) != 0 && averageTemperature > setPoint) { //occupied and warmer than set point --> turn on the fan (lab 2 and 3)
    int tempdiff = (averageTemperature - setPoint) * 10;    // calculate the temperature difference in tenths of a degree of the average temperature and the set point (lab12)
    fanDuty = map(tempdiff, 0, 50, MIN_DUTY, 255);          // map the temperature difference (0-5 degree Celsius) to a PWM duty cycle (15-255) (lab12)
    if (fanDuty > 255) fanDuty = 255;                 // limit the duty cycle to 255
  }
  else {
    fanDuty = 0;                    // room is not occupied or not warmer then the set point
  }
  ledcWrite(FAN_PIN, fanDuty); // set the PWM duty cycle for the fan (lab12)
  fanLevel = fanDuty * 100 / 255; // calculate the fan level (duty) in percentage (0-100%)
}

void updateScreen()                           //OLED-from lab8
{
  display.clearDisplay();                     // erase everything
  display.setTextSize(1);                     // small text
  display.setTextColor(SSD1306_WHITE);        // white text

  display.setCursor(0, 0);                    // top-left corner
  display.println("Study Room Station");      // title
  display.drawLine(0, 10, 127, 10, SSD1306_WHITE); // line under the title (Lab 8, Part V)

  display.setCursor(0, 16);                   // move below the line
  display.print("Room: ");
  if ((statusByte & Occupied_mask) != 0) {    // check if the room is occupied (bit 0) (Lab 2 and 3)
    display.println("Occupied");
  } else {
    display.println("Free");
  }
  display.print("Temp: ");
  display.print(averageTemperature, 1);              // average temperature with (number with one decimal place)
  display.println(" C");

  display.print("Setpoint: ");
  display.print(setPoint, 1);                     // set point with one decimal place
  display.println(" C");

  display.print("Fan: ");
  display.print(fanLevel);                       // fan level in percentage
  display.println("%");

  display.display();                          // show everything on the screen (Lab 8)
}

void handleDatapage() {
  JsonDocument data;                          // create a JSON document to hold the data

  if ((statusByte & Occupied_mask) != 0) {    // check if the room is occupied (bit 0)
    data["room"] = "Occupied";                // add the room status to the JSON document
  } else {
    data["room"] = "Free";
  }
  data["avg_temp"] = averageTemperature;      // add the average temperature to the JSON document
  data["setpoint"] = setPoint;              // add the set point to the JSON document
  data["fanLevel"] = fanLevel;                   // add the fan level to the JSON document
  data["status_byte"] = statusByte;         // add the status byte to the JSON document

  String output;                                 // create a string to hold the JSON output
  serializeJson(data, output);                  // convert the Json document into text and store it in output. 
  server.send(200, "application/json", output); // send the JSON output to the client, 200- HTTP says ok, application/json- content type(JSON not Html), output- the JSON text itself
}



void setup(){
  Serial.begin(115200);                           // starts the serial communication at 115200 baud rate

    // Shared SPI bus
  pinMode(OLED_CS, OUTPUT);               // OLED chip select is an output
  digitalWrite(OLED_CS, HIGH);            // OLED not selected
  pinMode(RFID_CS, OUTPUT);              // RFID chip select is an output
  digitalWrite(RFID_CS, HIGH);           // RFID not selected
  pinMode(SD_CS, OUTPUT);               // SD card chip select is an output
  digitalWrite(SD_CS, HIGH);            // SD card not selected


  SPI.begin();                            // start SPI on GPIO 18 (SCK), 19 (MISO), 23 (MOSI) (Lab 9)

  // OLED code (Lab 8)
  display.begin(SSD1306_SWITCHCAPVCC);    // start the OLED
  display.clearDisplay();                 // erase the screen
  display.setTextSize(1);                 // small text
  display.setTextColor(SSD1306_WHITE);    // white text
  display.setCursor(0, 0);                // top-left corner
  display.display();                      // show it

  Wire.begin();                               // starts the I2C communication

  if (bmp.begin(0x76)) {                      // (lab7) starts to communicate with the BMP280 sensor at address 0x76_low
    Serial.println("BMP280 Found at 0x76");  
  } else if (bmp.begin(0x77)) {               // check if the BMP280 sensor is connected at address 0x77_high
    Serial.println("BMP280 Found at 0x77");   
  } else {
    Serial.println("BMP280  Not Found");
  }


  //ADC settings (Lab 12)
  analogReadResolution(12);                   // 12-bit resolution (0-4095) (Lab 12)
  analogSetAttenuation(ADC_11db);              // measure the full 0 to 3.3V range (Lab 12) 

  // PWM settings (Lab 12)
  ledcAttach(FAN_PIN, PWM_FREQ, PWM_RES);   // sets the PWM channel for the fan (Lab 12)
  ledcWrite(FAN_PIN, 0);                    // start with the fan off (Lab 12)

  //Wifi(lab 7)
  WiFi.softAP(ssid, password);                 // creates the WiFi access point with the SSID and password
  Serial.print("IP address: ");               // print the IP address of the ESP32
  Serial.println(WiFi.softAPIP());            // print the IP address of the ESP32
  //web server to function (lab 7)
  server.on("/data", handleDatapage);         // when /data is opened, the handleDatapage function is called
  server.begin();                             // start the web server (listens to the requests on the port 80)
  Serial.println("Web server started");


  readTemperature();
  lastTempRead = millis();                // start the 2 s timer now (Lab 10)
}

void loop(){
  server.handleClient();                      // handle the web server requests (lab 7)
  if (millis() - lastTempRead >= TempReadInterval)    // Timer that reads the BMP280 every 2 s (Lab 10)
  {
    lastTempRead = millis();              // remember when this reading happened
    readTemperature();                    // read and update the average
  }

  readSetPoint();                          // read the set point from the potentiometer
  updateHot();                             // update the status byte by comparing the average temperature and the set point
  updateFan();                             // update the fan 
  

  if (millis() - lastDisplayUpdate >= DisplayUpdateInterval)      // Timer that updates the OLED every 500 ms
  {
    lastDisplayUpdate = millis();          // remember when the screen was updated
    updateScreen();                       // redraw the OLED
  }
}
