#include <Arduino.h>
#include <SPI.h>
#include <MFRC522.h>
#include <SD.h>

//Pins
#define HELP_BUTTON 14
#define RFID_SS 5 //chip select 
#define RFID_RST 27 //reset 
#define GREEN_LED 32 
#define RED_LED 33

MFRC522 rfid(RFID_SS, RFID_RST); //Object [Lecture 7 RFID]
String authorizedUIDs[] = {"D0 6E 91 5F"};
int numAuthorized = 1; //shows how many authorized UIDs are in the array

//Indicator Timer [Lab 9 Part V]
unsigned long indicatorStart = 0; //When the red LED turned on.
unsigned long indicatorTime = 0; //How long it should stay on. 
bool  indicatorOn = false; //is the timer running right now. 

String lastUID = ""; //last UID read from the card. [Lab 9]
unsigned long lastScanTime = 0; 

//Status byte [Lab 2]
//This variable to store 8 bit status byte
byte statusByte = 0b00000000; 
//This variable similar to lab 9 lastUID to store printed status byte. [Lab 9]
byte lastStatusByte = 0b11111111; 
byte helpMask = 0b00000100; //bit 2 = help requested
byte tooHotMask = 0b00000010; //bit 1 = too hot
byte occupiedMask = 0b00000001; //bit 0 = occupied

//Help timer, based off the RFID indicator timer
unsigned long helpStart = 0; //initialize
unsigned long helpTime = 10000; //10 seconds.

//buttonHelpFlag: raised (true) by the ISR when button help is pressed. [LAB 10]
volatile bool buttonHelpFlag = false;

//the time of last accepted press [Lab 10]
volatile unsigned long lastInterrupt = 0;


// A Callback is a variable that holds a function (no inputs, returns nothing). [LAB 10]
typedef void (*Callback)();
Callback buttonHelpCallback;   // what button A does

//SD [Lab 5]
//pin
const int chipSelect = 13;

//SD file
File dataFile;

//Functions

//SD card, function to take the event and append to the file [Lab 5]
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


// getUID() turns the card's UID bytes into text, for example "4A 1F 9C 02" [Lab 9]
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

//Match the uid to the array and return true or false. [Lab 9]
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

//print and turn on green led and set statusByte. [lab 9] event handler for authorized cards.
void onAccessGranted(String uid)
{
  Serial.println("ACCESS GRANTED");

  //Check in, if room is free.    
  if(!(statusByte & occupiedMask)) //if not 1(if not occupied)
  {
    statusByte |= occupiedMask; //set occupied bit to 1.
    digitalWrite(GREEN_LED, HIGH); //turn on green led
    Serial.println("Check in"); //print check in
    logEvent("Check in", uid); //enter these values in log file through logEvent function
  }

  //Second tap to check out.
  else
  {
    statusByte &= ~occupiedMask; //clear bit 0. 
    digitalWrite(GREEN_LED, LOW); //turn off green led
    Serial.println("Check out"); //print check out 
    logEvent("Check out", uid); 
  }
}

//Access denied [Lab 9]
void onAccessDenied()
{
  Serial.println("ACCESS DENIED");
  digitalWrite(RED_LED, HIGH);
  startIndicatorTimer(1000);
}

//stop timer and turn off red LED. [Lab 9]
void onTimerExpired()
{
  digitalWrite(RED_LED, LOW);
  indicatorOn = false;
  Serial.println("Ready");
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

  if (isAuthorized(uid) == true)
  {
    onAccessGranted(uid);
  }
  else
  {
    onAccessDenied();
  }
}

//[Lab 2]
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

//Event handler for help button [LAB 10]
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
  //Ignore presses les than 200 ms apart (debounce inside the ISR) [Lab 10]
  if (millis() - lastInterrupt > 200)
  {
    lastInterrupt = millis(); //remember when press happened
    buttonHelpFlag = true; // raise the flag for loop():
  }
}

void setup() {
  Serial.begin(115200);
  
  pinMode(chipSelect, OUTPUT);
  digitalWrite(chipSelect, HIGH);   // SD not selected
  pinMode(RFID_SS, OUTPUT);
  digitalWrite(RFID_SS, HIGH);      // RFID not selected


  //start the bus and reader [Lecture 7 RFID] 
  SPI.begin(); 
  rfid.PCD_Init();
  delay(10);
  rfid.PCD_DumpVersionToSerial(); //prints firmware version
  Serial.println("Tap a card..."); 

  //LED 
  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);

  //SD [Lab 5]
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


  //button needs to be input pullup because it is connected to ground when pressed. [LAB 10]
  pinMode(HELP_BUTTON, INPUT_PULLUP);

  //Interrupt [8]
  attachInterrupt(
    digitalPinToInterrupt(HELP_BUTTON), 
    helpbutton_ISR, FALLING);

  // Callbacks [LAB 10]
  // Under // Callbacks: choose which function each event calls.
  // No brackets 
  buttonHelpCallback = onHelpButtonPressed;  
}

void loop() 
{
  //card detection [Lecture 7 RFID][Lab 9]
  //true if card is near reader, Reads UID and gives true if it worked.
  if (rfid.PICC_IsNewCardPresent() == true && rfid.PICC_ReadCardSerial() == true)
  {
    String uid = getUID();
    onCardScanned(uid); //call function with the uid as parameter. 
    rfid.PICC_HaltA(); //puts card to sleep
    rfid.PCD_StopCrypto1(); //Ends the authenticated session
  } 

  //Timer for red LED [Lab 9]
  if (indicatorOn == true && millis() - indicatorStart >= indicatorTime)
  {
    onTimerExpired();
  }  

  //Help timer, clearing help
  //if help true and millis - when help started is greater than 10 sec, clear
  if ((statusByte & helpMask) && millis() - helpStart >= helpTime)
  {
    statusByte &= ~helpMask; //clear bit 2 [Lab 3]
    Serial.println("Help cleared");
  }



  // Button Help (interrupt) [LAB 10]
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

