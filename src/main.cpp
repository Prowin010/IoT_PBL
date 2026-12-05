#include <Arduino.h>
#include <SPI.h>
#include <MFRC522.h>

//Pins
#define HELP_BUTTON 14
#define RFID_SS 5
#define RFID_RST 27
#define GREEN_LED 32
#define RED_LED 33

MFRC522 rfid(RFID_SS, RFID_RST); //Object [Lecture 7 RFID]
String authorizedUIDs[] = {"D0 6E 91 5F"};
int numAuthorized = 1; //shows how many authorized UIDs are in the array

//Indicator Timer [Lab 9 Part V]
unsigned long indicatorStart = 0; //When the red LED turned on.
unsigned long indicatorTime = 0; //How long it should stay on. 
bool  indicatorOn = false; //is the timer running right now. 


//Status byte [Lab 2]
//This variable to store 8 bit status byte
byte statusByte = 0b00000000; 
//This variable similar to lab 9 lastUID to store printed status byte. [Lab 9]
byte lastStatusByte = 0b11111111; 
byte helpMask = 0b00000100; //bit 2 = help requested
byte tooHotMask = 0b00000010; //bit 1 = too hot
byte occupiedMask = 0b00000001; //bit 0 = occupied

//buttonHelpFlag: raised (true) by the ISR when button help is pressed. [LAB 10]
volatile bool buttonHelpFlag = false;

//the time of last accepted press [Lab 10]
volatile unsigned long lastInterrupt = 0;


// A Callback is a variable that holds a function (no inputs, returns nothing). [LAB 10]
typedef void (*Callback)();
Callback buttonHelpCallback;   // what button A does

//Functions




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
    Serial.println("Help requested");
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

void loop() {
  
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

