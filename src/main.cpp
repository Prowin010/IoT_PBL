#include <Arduino.h>
#include <Wire.h>                                //Enables I2C communication
#include <Adafruit_Sensor.h>                      // for the BMP280 sensor
#include <Adafruit_BMP280.h>                    //Enables BMP280 communication
#include <SPI.h>                                //SPI bus library for the OLED, RFID and SD card
#include <Adafruit_GFX.h>                     // text and graphics library for the OLED
#include <Adafruit_SSD1306.h>               // OLED library for the SSD1306 OLED display
#include <WiFi.h>                                 //WiFi library for the ESP32
#include <WebServer.h>                  //Web server library for the ESP32
#include <ArduinoJson.h>                       //JSON library for the ESP32
#include <MFRC522.h>
#include <SD.h>

//Pins
#define HELP_BUTTON 14
#define RFID_CS 5 //chip select 
#define RFID_RST 27 //reset 
#define GREEN_LED 32 
#define RED_LED 33
#define POT_PIN    34
#define FAN_PIN    25
#define OLED_DC    16
#define OLED_CS    17
#define OLED_RST   4
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64


MFRC522 rfid(RFID_CS, RFID_RST); //Object [11]
String authorizedUIDs[10] = {"D0 6E 91 5F","53 4E 11 56"}; //placed a fix amount, if bracket empty, it can only carry as many as its written 
int numAuthorized = 2; //shows how many authorized UIDs are in the array

//master card [7]
String masterUID1 = "FC E7 2C 06";
String masterUID2 = "EA E0 2D 06";
int masterAuthorizes = 2; //max allowed of master cards 
bool managementMode =  false; //keep the management fals euntil master card tapped


//Indicator Timer [7]
unsigned long indicatorStart = 0; //When the red LED turned on.
unsigned long indicatorTime = 0; //How long it should stay on. 
bool  indicatorOn = false; //is the timer running right now. 

String lastUID = ""; //last UID read from the card. [7]
unsigned long lastScanTime = 0; 

//Status byte [1]
//This variable to store 8 bit status byte
byte statusByte = 0b00000000; 
//This variable similar to lab 9 lastUID to store printed status byte. [7]
byte lastStatusByte = 0b11111111; 
byte helpMask = 0b00000100; //bit 2 = help requested
byte TooHot_mask = 0b00000010; //bit 1 = too hot
byte Occupied_mask = 0b00000001; //bit 0 = occupied

//Help timer, based off the RFID indicator timer
unsigned long helpStart = 0; //initialize
unsigned long helpTime = 10000; //10 seconds.

//buttonHelpFlag: raised (true) by the ISR when button help is pressed. [8]
volatile bool buttonHelpFlag = false;

//the time of last accepted press [Lab 10]
volatile unsigned long lastInterrupt = 0;

// A Callback is a variable that holds a function (no inputs, returns nothing). [8]
typedef void (*Callback)();
Callback buttonHelpCallback;   // what button A does

//SD [3]
//pin
const int chipSelect = 13;

//SD file
File dataFile;

Adafruit_SSD1306 display(          // OLED on the shared hardware SPI bus 
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &SPI,
  OLED_DC,
  OLED_RST,
  OLED_CS 
);    

Adafruit_BMP280 bmp;                           // initialises the BMP280 sensor
float temperature;                             // initialises the temperature variable [5]

//temperature reading [9]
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
const int MIN_DUTY = 30;                            // minimum duty cycle for the fan to start spinning


//Set point (temperature) and fan
float setPoint = 0;                                     // set point for the fan
int fanDuty = 0;                                           // PWM duty cycle for the fan (0-255)
int fanLevel = 0;                                         // fan level in percentage (0-100%)

//wifi and web server [5]
const char* ssid = "StudyRoom__";                          // WiFi SSID
const char* password = "123456789";                   // WiFi password
WebServer server(80);                                 // create a web server on port 80

//Functions

//SD card, function to take the event and append to the file [3]
void logEvent(String eventName, String uid)
{
  //Time since the startup to log the time of event
  long eventTime = millis() / 1000; 

  dataFile = SD.open("/log.csv", FILE_APPEND); //open the log file and write
  dataFile.print(eventTime); //print the time of event
  dataFile.print(","); //comma separated
  dataFile.print(eventName); //print event
  dataFile.print(",");
  dataFile.println(uid); //print uid 
  dataFile.close(); //save changes and close file

}

// getUID() turns the card's UID bytes into text, for example "4A 1F 9C 02" [7]
String getUID()
{
  String uid = "";
  for (byte i = 0; i < rfid.uid.size; i++)
  {
    if (rfid.uid.uidByte[i] < 0x10)
    {
      uid = uid + "0";
    }
    uid = uid + String(rfid.uid.uidByte[i], HEX);
    if (i < rfid.uid.size - 1)
    {
      uid = uid + " ";
    }
  }
  uid.toUpperCase();
  return uid;
}

//Match the uid to the array and return true or false. [7]
bool isAuthorized(String uid)
{
  for (int i = 0; i < numAuthorized; i++)
  {
    if (uid == authorizedUIDs[i])
    {
      return true;
    }
  }
  return false;
}

//Start the Timer when card scanned that will determine duration of red LED.
void startIndicatorTimer(unsigned long duration)
{
  indicatorStart = millis(); //time since start of esp32
  indicatorTime = duration;
  indicatorOn = true;
}

//print and turn on green led and set statusByte. [7] event handler for authorized cards.
void onAccessGranted(String uid)
{
  Serial.println("ACCESS GRANTED");

  //Check in, if room is free.    
  if(!(statusByte & Occupied_mask)) //if not 1(if not occupied)
  {
    statusByte |= Occupied_mask; //set occupied bit to 1.
    digitalWrite(GREEN_LED, HIGH); //turn on green led
    Serial.println("Check in"); //print check in
    logEvent("Check in", uid); //enter these values in log file through logEvent function
  }

  //Second tap to check out.
  else
  {
    statusByte &= ~Occupied_mask; //clear bit 0. 
    digitalWrite(GREEN_LED, LOW); //turn off green led
    Serial.println("Check out"); //print check out 
    logEvent("Check out", uid); 
  }
}

//Access denied [7]
void onAccessDenied()
{
  Serial.println("ACCESS DENIED");
  digitalWrite(RED_LED, HIGH);
  startIndicatorTimer(1000);
}

//stop timer and turn off red LED. [7]
void onTimerExpired()
{
  digitalWrite(RED_LED, LOW);
  indicatorOn = false;
  Serial.println("Ready");
}

//function to remove card if alreaduy in the list or add card if new uid [7] 
void managedMode(String uid)
{
  for(int i = 0; i < numAuthorized; i++) //loop through each card presently in the array 
  {
    if(uid == authorizedUIDs[i]) //if the currently scanned card has a match in the array
    {
      authorizedUIDs[i] = authorizedUIDs[numAuthorized -1]; //make this card the last uid in the array
      numAuthorized = numAuthorized - 1; //this is the part that removes the last uid in the array
      Serial.println("Card removed");
      managementMode = false; //stop management mode
      return;
    }
  }
  authorizedUIDs[numAuthorized] = uid; //if not found then add the uid to the array
  numAuthorized = numAuthorized + 1; //this line adds the card to authorized list
  Serial.println("Card added");
  managementMode = false; //stop management
}

//[lab 9]
void onCardScanned(String uid)
{
  //ignore same card if tapped again within 2 seconds. [Lab 9]
  //uid == lastUID, is it the same card. lastUID remembers last card UID
  //millis() - lastScanTime < 2000, is it within 2 seconds of the last scan.
  //millis() is the time now, lastScanTime is the time of the last scan. If the difference is less than 2000 ms, ignore it.
  if (uid == lastUID && millis() - lastScanTime < 2000)
  {
    Serial.println("Repeat ignored");
    return;
  }
  lastUID = uid; //store the last UID read from the card to compare in the next loop iteration.
  lastScanTime = millis();

  Serial.print("Card UID: ");
  Serial.println(uid);


  if (uid == masterUID1 || uid == masterUID2) //first loop will activate management mode if any of the master cards are scanned
  {
    managementMode = true;
  }
  else if(managementMode == true) //next loop will call hte function to add or remove card
  {
    managedMode(uid);
  }
  else if (isAuthorized(uid) == true)//otherwise if just the card is scanned and management mode if OFF then regular access allow ro deny

  {
    onAccessGranted(uid);//regular access card 
  }
  else
  {
    onAccessDenied();//deny function if uid not in array
  }
}

//[1]
//Prints 8 bits
//for loop takes the byte value parameter and decrements count starting from MSB
void printBinaryByte(byte value)
{
  for(int i = 7; i >= 0; i--)
  {
    Serial.print((value >> i) & 1); //shift by i and mask with 1 to get the bit value
  }
  Serial.println();
}

//Event handler for help button [8]
//Prints the "Help requested" message and sets the help bit in the status byte
void onHelpButtonPressed()
{
  //if the help bit is 0, set it to 1 and print the message
  //if its not 1, print; if its not 0, 
  if (!(statusByte & helpMask)) //& to check bit 2 if ON or OFF. 
  {
    statusByte |= helpMask; //set and store the help bit in statusByte. 
    helpStart = millis(); //start help timer
    Serial.println("Help requested");
    logEvent("Help", "");
  }
}

//[LAB 10]
void IRAM_ATTR helpbutton_ISR() {
  //Ignore presses les than 200 ms apart (debounce inside the ISR) [8]
  if (millis() - lastInterrupt > 200)
  {
    lastInterrupt = millis(); //remember when press happened
    buttonHelpFlag = true; // raise the flag for loop():
  }
}


float getAverageTemperature() {                         //average temperature of the stored values [9]
  float sum = 0;
  for (int i = 0; i < sampleCount; i++) {               //only the readings stored so far
    sum += samples[i];
  }
  return sum / sampleCount;                             // divide by how many readings we have to get the average
}

void readTemperature()
{
  temperature = bmp.readTemperature(); // read the temperature in °C [5] (read the average in serial print -inspired from lab11)
  samples[readIndex] = temperature;     // stores the value at the current position in the array
  readIndex++;                          // moves to the next position
  if (readIndex >= NUM_SAMPLES)         // if we passed the last position (9)
  {
    readIndex = 0;                      // go back to the start: the oldest reading gets replaced
  }

  if (sampleCount < NUM_SAMPLES)          // The sample count isnt full yet, so we can increment it [9]
  {
    sampleCount++;                        // count one more stored reading
  }
  averageTemperature = getAverageTemperature();             // calculate the new average

  //Serial.print("Temperature: ");          // print the new reading and the average [5]
  //Serial.print(temperature);
  //Serial.println(" C");
}

void readSetPoint() {                          // read the set point value from the potentiometer and turn it into a temperature set point (18 to 30 degree Celsius) [10]
  int potValue = analogRead(POT_PIN);      // read the potentiometer value (0-4095)
  int setpointValue = map(potValue, 0, 4095, 36, 60); // map the potentiometer value (0-4095) to a temperature range (36-60)
  setPoint = setpointValue / 2.0;           // divide by 2 to get the temperature in degree Celsius (18-30)

}

void updateHot() {                              // check if the average temperature is higher than the set point and update the status byte (masks-or,and,not --> [1][2]
  if (averageTemperature > setPoint) {          // if the average temperature is higher than the set point, set bit 1
    statusByte = statusByte | TooHot_mask;              // set the too hot bit to 1
  } else if (averageTemperature < setPoint - 0.5) {          // if the temp is at least 0.5 degree lower than the set point, clear bit 1)
    statusByte = statusByte & ~TooHot_mask;             // set the too hot bit to 0
  }
}

void updateFan() {                                  //fans runs when it is occupied and the average temperature is higher than the set point
  if ((statusByte & Occupied_mask) != 0 && averageTemperature > setPoint) { //occupied and warmer than set point --> turn on the fan [1][2]
    int tempdiff = (averageTemperature - setPoint) * 10;    // calculate the temperature difference in tenths of a degree of the average temperature and the set point [10]
    fanDuty = map(tempdiff, 0, 50, MIN_DUTY, 255);          // map the temperature difference (0-5 degree Celsius) to a PWM duty cycle (15-255) [10]
    if (fanDuty > 255) fanDuty = 255;                 // limit the duty cycle to 255
  }
  else {
    fanDuty = 0;                    // room is not occupied or not warmer then the set point
  }
  ledcWrite(FAN_PIN, fanDuty); // set the PWM duty cycle for the fan [10]
  fanLevel = fanDuty * 100 / 255; // calculate the fan level (duty) in percentage (0-100%)
}

void updateScreen()                           //OLED-from [6]
{
  display.clearDisplay();                     // erase everything
  display.setTextSize(1);                     // small text
  display.setTextColor(SSD1306_WHITE);        // white text

  display.setCursor(0, 0);                    // top-left corner
  display.println("Study Room Station");      // title
  display.drawLine(0, 10, 127, 10, SSD1306_WHITE); // line under the title [6]

  display.setCursor(0, 16);                   // move below the line
  display.print("Room: ");
  if ((statusByte & Occupied_mask) != 0) {    // check if the room is occupied (bit 0) [1][2]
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

  display.display();                          // show everything on the screen [6]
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
  pinMode(chipSelect, OUTPUT);               // SD card chip select is an output
  digitalWrite(chipSelect, HIGH);            // SD card not selected

  SPI.begin();                            // start SPI on GPIO 18 (SCK), 19 (MISO), 23 (MOSI) (Lab 9)

  // OLED code [6]
  display.begin(SSD1306_SWITCHCAPVCC);    // start the OLED
  display.clearDisplay();                 // erase the screen
  display.setTextSize(1);                 // small text
  display.setTextColor(SSD1306_WHITE);    // white text
  display.setCursor(0, 0);                // top-left corner
  display.display();                      // show it

  Wire.begin();                               // starts the I2C communication

  if (bmp.begin(0x76)) {                      // [5] starts to communicate with the BMP280 sensor at address 0x76_low
    Serial.println("BMP280 Found at 0x76");  
  } else if (bmp.begin(0x77)) {               // check if the BMP280 sensor is connected at address 0x77_high
    Serial.println("BMP280 Found at 0x77");   
  } else {
    Serial.println("BMP280  Not Found");
  }

  //ADC settings [10]
  analogReadResolution(12);                   // 12-bit resolution (0-4095) [10]
  analogSetAttenuation(ADC_11db);              // measure the full 0 to 3.3V range [10] 

  // PWM settings [10]
  ledcAttach(FAN_PIN, PWM_FREQ, PWM_RES);   // sets the PWM channel for the fan [10]
  ledcWrite(FAN_PIN, 0);                    // start with the fan off [10]

  //Wifi[5]
  WiFi.softAP(ssid, password);                 // creates the WiFi access point with the SSID and password
  Serial.print("IP address: ");               // print the IP address of the ESP32
  Serial.println(WiFi.softAPIP());            // print the IP address of the ESP32
  //web server to function [5]
  server.on("/data", handleDatapage);         // when /data is opened, the handleDatapage function is called
  server.begin();                             // start the web server (listens to the requests on the port 80)
  Serial.println("Web server started");

  readTemperature();
  lastTempRead = millis();                // start the 2 s timer now [8]
  
  //Sam 
  //start the bus and reader [11]
  rfid.PCD_Init();
  delay(10);
  rfid.PCD_DumpVersionToSerial(); //prints firmware version
  Serial.println("Tap a card..."); 

  //LED 
  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);

  //SD [3]
  Serial.println("Initializing SD Card...");
  if(SD.begin(chipSelect)) //starts communication with the SD card
  {
    Serial.println("SD Card Found");
  }
  else 
  {
    Serial.println("SD Card Not Found");
  }

  //starts a new csv file at startup
  if(SD.exists("/log.csv"))
  {
    SD.remove("/log.csv");
  }

  dataFile = SD.open("/log.csv", FILE_WRITE); //opens file for writing
  dataFile.println("Time,Event,UID"); 
  dataFile.close();//saves changes and closes file

  //button needs to be input pullup because it is connected to ground when pressed. [8]
  pinMode(HELP_BUTTON, INPUT_PULLUP);

  //Interrupt [8]
  attachInterrupt(
    digitalPinToInterrupt(HELP_BUTTON), 
    helpbutton_ISR, FALLING);

  // Callbacks [8]
  // Under // Callbacks: choose which function each event calls.
  // No brackets 
  buttonHelpCallback = onHelpButtonPressed;  
}


void loop(){
  server.handleClient();                      // handle the web server requests [5]
  if (millis() - lastTempRead >= TempReadInterval)    // Timer that reads the BMP280 every 2 s [8]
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

  //card detection [7][11]]
  //true if card is near reader, Reads UID and gives true if it worked.
  if (rfid.PICC_IsNewCardPresent() == true && rfid.PICC_ReadCardSerial() == true)
  {
    String uid = getUID();
    onCardScanned(uid); //call function with the uid as parameter. 
    rfid.PICC_HaltA(); //puts card to sleep
    rfid.PCD_StopCrypto1(); //Ends the authenticated session
  } 

  //Timer for red LED [7]
  if (indicatorOn == true && millis() - indicatorStart >= indicatorTime)
  {
    onTimerExpired();
  }  

  //Help timer, clearing help
  //if help true and millis - when help started is greater than 10 sec, clear
  if ((statusByte & helpMask) && millis() - helpStart >= helpTime)
  {
    statusByte &= ~helpMask; //clear bit 2 [2]
    Serial.println("Help cleared");
  }

  // Button Help (interrupt) [8]
  // Flag pattern: did the ISR raise the flag?
  if (buttonHelpFlag == true)
  {
    buttonHelpFlag = false;   // lower the flag first, so the press is handled once
    //onButtonBPressed();    // then call the handler
    buttonHelpCallback();     // call the callback instead
  }

  //[Lab 9] Like the repeat filter. LastUID = uid. So the next loop it can compare and ignore repeat.
  if (statusByte != lastStatusByte) //if the status byte has changed, print it
  {
    Serial.print("Status: ");
    printBinaryByte(statusByte);
    lastStatusByte = statusByte; //store the new status byte for next comparison
  }
}
