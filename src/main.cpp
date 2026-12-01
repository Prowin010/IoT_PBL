#include <Arduino.h>

#define HELP_BUTTON 14

//buttonHelpFlag: raised (true) by the ISR when button help is pressed. [LAB 10]
volatile bool buttonHelpFlag = false;

//the time of last accepted press [Lab 10]
volatile unsigned long lastInterrupt = 0;


// A Callback is a variable that holds a function (no inputs, returns nothing). [LAB 10]
typedef void (*Callback)();
Callback buttonHelpCallback;   // what button A does

//keep the system state in one 8-bit status byte 
  //(bit 0 = occupied, bit 1 = too hot, bit 2 = help requested), 
  //use masks to set, clear and test the bits, and 
  //print the byte in binary over UART every time it changes [Lab 2]

//[Lab 2]
byte readStatusByte()
{
  byte value = 0x00;
  //bit 0 = occupied: Green LED pin;
  //value |= (!digitalRead(32)) << 0;

  //bit 1 = too hot: BMP280 pin;
  //value |= (!digitalRead(21)) << 1;

  //bit 2 = help requested: Button pin;
  value |= (!digitalRead(14)) << 2;

  return value;
}

//[Lab 2]  
void printBinaryByte(byte value)
{
  for(int i = 7; i >= 0; i--)
  {
    Serial.print((value >> i) & 1);
  }

}

//Event handler for help button [LAB 10]
void onHelpButtonPressed()
{
  Serial.print("Help");   // print the text...
  Serial.print("\n");
  byte statusByte = readStatusByte();
  printBinaryByte(statusByte);
}

//[LAB 10]
void IRAM_ATTR helpbutton_ISR() {
  //Ignore presses les than 200 ms apart (debounce inside the ISR) [Lab 10]
  if (millis() - lastInterrupt > 200)
  {
    lastInterrupt = millis(); //remember when press happened
    buttonHelpFlag = true; // raise the flag for loop(): true or false?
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
  // No brackets here – you store the function, you do not run it.
  buttonHelpCallback = onHelpButtonPressed;     // button A arms and disarms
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

}

