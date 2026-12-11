#ifndef CLP_IoT_H
#define CLP_IoT_H

#include <Arduino.h>
#include <stdint.h>
#include <strings.h>
#include <LiquidCrystal.h>
#include <PN532.h>
#include <PN532_HSU.h>
#include <NfcAdapter.h>


#define CLP_DIDATICA_IOT
#define CLPIoT_VERSION "0.1.0"
#ifndef MAX_DUTY_CYCLE_IN
    #define MAX_DUTY_CYCLE_IN 4095 // Maximum value for analog input (0-4095)
#endif
#ifndef MAX_DUTY_CYCLE_OUT
    #define MAX_DUTY_CYCLE_OUT 255 // Maximum value for analog output (0-255)
#endif



/* LCD 16x2 Display Board pins */
#define LCD_WIDTH 16
#define LCD_HEIGHT 2

/**/
#define MAX_NUM_INPUTS 7
#define MAX_NUM_OUTPUTS 7

typedef enum {
    SN74HC595 = 0, // Initial state of the shift register
    LED1 = 1,      // LED 1
    LED2 = 2,      // LED 2
    LED3 = 3,      // LED 3
    LED4 = 4,      // LED 4
    LED5 = 5,      // LED 5
    LED6 = 6,      // LED 6
    LED7 = 7,      // LED 7
    LED8 = 15,     // LED 8
    LED9 = 14,     // LED 9
    LED10 = 13,    // LED 10
    LED11 = 12,    // LED 11
    LED12 = 11,    // LED 12
    LED13 = 10,    // LED 13
    LED14 = 9      // LED 14
} SN74HC595_t;

typedef enum {
    PIN_O3 = 1,
    PIN_D5 = 2,
    PIN_O4 = 3,
    PIN_D6 = 4,
    PIN_D7 = 5,
    PIN_ST = 12,
    PIN_DS = 13,
    PIN_SH = 14,
    PIN_D4 = 15,
    PIN_RX = 16,
    PIN_TX = 17,
    PIN_O7 = 18,
    PIN_O6 = 19,
    PIN_O5 = 21,
    PIN_O2 = 22,
    PIN_O1 = 23,
    PIN_I7 = 25,
    PIN_RS = 26,
    PIN_ENABLE = 27,
    PIN_I5 = 32,
    PIN_I6 = 33,
    PIN_I3 = 34,
    PIN_I4 = 35,
    PIN_I1 = 36,
    PIN_I2 = 39
} pinout_t;

class CLPIoT {
    public:
        CLPIoT(); // Constructor to initialize the CLPIoT class ||* DOESN'T INITIATE THE NFC ADAPTER*||
        CLPIoT(NfcAdapter* nfc); // Constructor to initialize the CLPIoT class
        void print(int pos, String msg, String setup); // Function to print a message on the LCD display at a specific position
        void begin(){begin("CLP IoT");} // Function to initialize the all peripherals
        void begin(String lcd_title); // Function to initialize the all peripherals

        /* Setup functions for the CLPIoT class */
        void setupLCDsize(uint32_t width, uint32_t height); // Function to setup the LCD display with default pins
        
        void setupLCDpins(uint8_t reset_pin, uint8_t enable_pin, uint8_t d4, uint8_t d5, uint8_t d6, uint8_t d7, uint32_t width, uint32_t height); // Function to setup the LCD display with custom pins
        void setupOUTPUTpins(uint8_t outputs[]); // Function to setup the OUTPUT pins
        void setupINPUTpins(uint8_t inputs[]); // Function to setup the INPUT pins
        void setupCHIPpins(uint8_t data_pin, uint8_t clock_pin, uint8_t latch_pin); // Function to setup the shift register pins
        void setupNFCpins(uint8_t rx_pin, uint8_t tx_pin); // Function to setup the NFC reader pins

        void setupInDutyCycle(uint32_t duty_cycle); // Function to setup the input duty cycle
        void setupOutDutyCycle(uint32_t duty_cycle); // Function to setup the output duty cycle

        /* Functions to control the OUTPUT, INPUT and LEDs pins */
        void WriteLED(uint8_t leds, bool value); // Function to write the state of the LED based on the pin value
        void dWrite(pinout_t pin, bool status); // Function to set the state of the digital pin
        void aWrite(pinout_t pin, uint64_t value); // Function to set the state of the analog pin
        int dRead(pinout_t pin); // Function to set the state of the digital input pin
        int aRead(pinout_t pin); // Function to set the state of the digital input pin

        /* Functions to control the PN532 NFC Reader */
        void setNFCAdapter(void); // Funcion to create an NFC Adapter object with valid pointer
        bool waitTag(uint32_t timeout_ms = 50); // Checks for a TAG in the reader field (TRUE if there's one)
        bool eraseNfcTag(void); // Function to erase the NFC tag
        bool resetNfcTag(void); // Function to reset the NFC tag to factory settings
        bool formatNfcTag(void); // Function to format the NFC tag as NDEF
        bool readNfcTag(void); // Function to read the NFC tag
        bool writeNfcTag(const int8_t* data, size_t len); // Function to write raw bytes in the NFC tag
        const char* getTagID(void); // Function to return the last ID read
        const int8_t* getTagData(void); // Function to return the content (state vector) of the last TAG read
        size_t getTagDataLen(void); // Function to return the length in bytes of that content

        /* Functions to control the WiFi Conection */
    private:
        LiquidCrystal lcd = LiquidCrystal(PIN_RS, PIN_ENABLE, PIN_D4, PIN_D5, PIN_D6, PIN_D7); // Create an instance of the LiquidCrystal class
        NfcAdapter* nfcAdapter = nullptr; // Pointer to the NfcAdapter class
        PN532_HSU* _pn532hsu = nullptr; // Pointer to the PN532_HSU class

        char _tagID[32] = ""; // Array for holding the value of the last TAG ID
        // bool _tagPresent = false;
        // bool _opLocked = false; // Blocks repeating a write/erase on the same TAG until it leaves the reader
        int8_t _tagData[32]; // Content of the last TAG read
        size_t _tagDataLen = 0; // Length of that content

        unsigned int _reg = 0B0000000000000000; // Variable to store the state of the shift register

        /* Duty cycle for analog input and output */
        uint32_t _in_duty_cycle = MAX_DUTY_CYCLE_IN; // Maximum duty cycle for analog input
        uint32_t _out_duty_cycle = MAX_DUTY_CYCLE_OUT; // Maximum duty cycle for analog output

        /* Shift Register pins */
        uint8_t _DS = PIN_DS; // Data pin for the shift register
        uint8_t _SH_CP = PIN_SH; // Clock pin for the shift register
        uint8_t _ST_CP = PIN_ST; // Latch pin for the shift register

        /* NFC Reader pins */
        uint8_t _rx0 = PIN_RX; // RX pin for the NFC reader
        uint8_t _tx0 = PIN_TX; // TX pin for the NFC reader


        /* LCD display setup */
        uint8_t _RS = PIN_RS; // RS pin for the LCD
        uint8_t _Enable = PIN_ENABLE; // Enable pin for the LCD
        uint8_t _D4 = PIN_D4; // D4 pin for the LCD
        uint8_t _D5 = PIN_D5; // D5 pin for the LCD
        uint8_t _D6 = PIN_D6; // D6 pin for the LCD
        uint8_t _D7 = PIN_D7; // D7 pin for the LCD
        uint32_t _lcd_width = LCD_WIDTH; // Width of the LCD display
        uint32_t _lcd_height = LCD_HEIGHT; // Height of the LCD display

        /* OUTPUT, INPUT and LED setup */
        uint8_t _num_inputs = MAX_NUM_INPUTS; // Number of INPUT pins
        uint8_t _num_outputs = MAX_NUM_OUTPUTS; // Number of OUTPUT pins
        uint8_t* _input = new uint8_t[_num_inputs]{PIN_I1, PIN_I2, PIN_I3, PIN_I4, PIN_I5, PIN_I6, PIN_I7}; // Array to store the INPUT pins
        uint8_t* _output = new uint8_t[_num_outputs]{PIN_O1, PIN_O2, PIN_O3, PIN_O4, PIN_O5, PIN_O6, PIN_O7}; // Array to store the OUTPUT pins
        uint8_t* _leds = new uint8_t[_num_inputs + _num_outputs]{LED1, LED2, LED3, LED4, LED5, LED6, LED7, LED8, LED9, LED10, LED11, LED12, LED13, LED14}; // Array to store the LEDs

        void setupLEDS(uint8_t num_leds); // Function to setup the LED pins
        void setShiftRegister(uint8_t pin, bool status); // Function to set the state of the shift register
};
    
extern CLPIoT clpiot; // Declare an instance of the CLPIoT class


#endif