#include "CLP_IoT.h"


CLPIoT::CLPIoT() {
    nfcAdapter = nullptr; // Initialize the NfcAdapter pointer to nullptr
}

CLPIoT::CLPIoT(NfcAdapter* nfc) {
    nfcAdapter = nfc; // Initialize the NfcAdapter pointer with the provided NfcAdapter instance
}

void CLPIoT::print(int pos, String msg, String setup) {
    setup.toLowerCase();
    if (pos < 0 || pos >= _lcd_height) {
        printf("Invalid position for LCD display. Must be between 0 and %d.\n", _lcd_height - 1);
        return; // Return if the position is out of range
    } else if (msg.length() > _lcd_width) {
        printf("Message length exceeds LCD width. Must be less than or equal to %d characters.\n", _lcd_width);
        return; // Return if the message is too long
    } else if (setup != "left" && setup != "center" && setup != "right") {
        printf("Invalid setup for LCD display. Must be 'left', 'center', or 'right'.\n");
        return; // Return if the setup is invalid
    }

    char text[_lcd_width + 1]; // Create a character array to hold the text to be printed
    char padding[_lcd_width + 1]; // Create a character array to hold the padding
    
    for(int i = 0; i <= _lcd_width; i++) padding[i] = i != _lcd_width ? ' ':'\0';
    setup.toLowerCase();

    if (!strcmp(setup.c_str(), "left")) snprintf(text, _lcd_width + 1, "%s%s", msg.c_str(), padding);
    else {
        int space = _lcd_width - msg.length();
        if (!strcmp(setup.c_str(), "right")) snprintf(text, _lcd_width + 1, "%*.*s%s", space, space, padding, msg.c_str());
        space = (space + space%2)/2;
        if (!strcmp(setup.c_str(), "center")) snprintf(text, _lcd_width + 1, "%*.*s%s%s", space, space, padding, msg.c_str(), padding);
    }

    lcd.setCursor(0, pos);
    lcd.print(text);
}

void CLPIoT::begin(String lcd_title) {
    lcd.begin(_lcd_width, _lcd_height); // Initialize the LCD display with the specified width and height
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Starting System");
    delay(1000);
    
    pinMode(_DS, OUTPUT);
    pinMode(_SH_CP, OUTPUT);
    pinMode(_ST_CP, OUTPUT);
    
    setShiftRegister(SN74HC595, HIGH); // Initialize the shift register to HIGH
    delay(2000); // Wait for 2 seconds after initializing the shift register
    setShiftRegister(SN74HC595, LOW); // Set the shift register to LOW to clear it
    delay(100); // Wait for 0,1 seconds
    lcd.clear(); // Clear the LCD display
    print(0, lcd_title, "center"); // Print the LCD title on the display

    if (nfcAdapter != nullptr) {
        nfcAdapter->begin(); // Initialize the NFC adapter if it is not null
        Serial.print("NFC Adapter Initialized !\n");
    }else{
        Serial.print("No valid NFC Adapter pointer !\n");
        setNFCAdapter();
    }
}

void CLPIoT::setupLCDsize(uint32_t width, uint32_t height) {
    _lcd_width = width; // Set the width of the LCD display
    _lcd_height = height; // Set the height of the LCD display
}

void CLPIoT::setupLCDpins(uint8_t reset_pin, uint8_t enable_pin, uint8_t d4, uint8_t d5, uint8_t d6, uint8_t d7, uint32_t width, uint32_t height) {
    _RS = reset_pin; // Set the RS pin for the LCD
    _Enable = enable_pin; // Set the Enable pin for the LCD
    _D4 = d4; // Set the D4 pin for the LCD
    _D5 = d5; // Set the D5 pin for the LCD
    _D6 = d6; // Set the D6 pin for the LCD
    _D7 = d7; // Set the D7 pin for the LCD
    _lcd_width = width; // Set the width of the LCD display
    _lcd_height = height; // Set the height of the LCD display
    lcd = LiquidCrystal(_RS, _Enable, _D4, _D5, _D6, _D7);
}

void CLPIoT::setupLEDS(uint8_t num_leds) {
    uint8_t *new_leds = new uint8_t[num_leds]; // Create a new array for the LED pins

    int j = 0; // Initialize the counter for the INPUT pins
    for (int i = 0; i < _num_inputs; i++, j++) {
        if (j%8 == 0) j++; // Skip the LED pins that are already assigned to the OUTPUT pins
        new_leds[i] = i + 1; // Copy the LED pins from the original array
    }

    j = 0; // Initialize the counter for the OUTPUT pins
    const uint8_t cont = 8*(_num_inputs%8 ? (_num_inputs/8 + 1) : _num_inputs/8) + _num_outputs*8/7 + _num_outputs%7; // Calculate the starting point for the LED pins based on the number of INPUT and OUTPUT pins
    for (int i = 0; i < _num_outputs; i++, j++) {
        if ((cont - j)%8 == 0) j++; // Skip the LED pins that are already assigned to the INPUT pins
        new_leds[i + _num_inputs] = cont - j; // Copy the LED pins from the original array
    }

    delete[] _leds; // Delete the original array to free memory

    _leds = new_leds; // Assign the new array to the original pointer
}

void CLPIoT::setupOUTPUTpins(uint8_t outputs[]) {
    _num_outputs = sizeof(outputs)/sizeof(outputs[0]); // Set the number of OUTPUT pins
    uint8_t *new_outputs = new uint8_t[_num_outputs]; // Create a new array for the OUTPUT pins

    for (int i = 0; i < _num_outputs; i++) new_outputs[i] = outputs[i]; // Copy the OUTPUT pins from the original array

    delete[] _output; // Delete the original array to free memory

    _output = new_outputs; // Assign the new array to the original pointer

    setupLEDS(_num_outputs + _num_inputs);
}

void CLPIoT::setupINPUTpins(uint8_t inputs[]) {
    _num_inputs = sizeof(inputs)/sizeof(inputs[0]); // Set the number of INPUT pins
    uint8_t *new_inputs = new uint8_t[_num_inputs]; // Create a new array for the INPUT pins
    uint8_t *new_leds = new uint8_t[_num_inputs]; // Create a new array for the LED pins

    for (int i = 0; i < _num_inputs; i++) new_inputs[i] = inputs[i]; // Copy the INPUT pins from the original array

    delete[] _input; // Delete the original array to free memory

    _input = new_inputs; // Assign the new array to the original pointer

    setupLEDS(_num_outputs + _num_inputs);
}

void CLPIoT::setupCHIPpins(uint8_t data_pin, uint8_t clock_pin, uint8_t latch_pin) {
    _DS = data_pin; // Set the data pin for the shift register
    _SH_CP = clock_pin; // Set the clock pin for the shift register
    _ST_CP = latch_pin; // Set the latch pin for the shift register
}

void CLPIoT::setupNFCpins(uint8_t rx_pin, uint8_t tx_pin) {
    _rx0 = rx_pin; // Set the RX pin for the NFC reader
    _tx0 = tx_pin; // Set the TX pin for the NFC reader
}

void CLPIoT::setupInDutyCycle(uint32_t duty_cycle) {
    if (duty_cycle > MAX_DUTY_CYCLE_IN) {
        printf("Invalid duty cycle for input. Must be less than %d.\n", MAX_DUTY_CYCLE_IN);
        return; // Return if the duty cycle is out of range
    }
    _in_duty_cycle = duty_cycle; // Set the input duty cycle
}

void CLPIoT::setupOutDutyCycle(uint32_t duty_cycle) {
    if (duty_cycle > MAX_DUTY_CYCLE_OUT) {
        printf("Invalid duty cycle for output. Must be less than %d.\n", MAX_DUTY_CYCLE_OUT);
        return; // Return if the duty cycle is out of range
    }
    _out_duty_cycle = duty_cycle; // Set the output duty cycle
}

void CLPIoT::setShiftRegister(uint8_t pin, bool status) {
    digitalWrite(_ST_CP, 0); // Set the latch pin low to start
    if (pin == SN74HC595) {
        for (int i = 0; i < (_num_inputs + _num_outputs); i++) {
            if (status)
                _reg |= (1 << _leds[i]); // Set the bit for the specific LED
            else
                _reg &= ~(1 << _leds[i]); // Clear the bit for the specific LED
        }
    } else {
        if (status) _reg |= (1 << pin); // Set the bit for the specific LED
        else _reg &= ~(1 << pin); // Clear the bit for the specific LED
    }
    byte lowLED = lowByte(_reg); // Get the lower byte of the register
    byte highLED = highByte(_reg); // Get the higher byte of the register
    shiftOut(_DS, _SH_CP, MSBFIRST, highLED); // Set the state of the shift register
    shiftOut(_DS, _SH_CP, MSBFIRST, lowLED); // Set the state of the shift register
    digitalWrite(_ST_CP, 1); // Set the latch pin high to apply the change
}

void CLPIoT::WriteLED(uint8_t leds, bool value) {
    int i = 0; // Flag to indicate if the LED pin is found
    for (; i < _num_inputs + _num_outputs; i++)
        if (_leds[i] == leds || leds == SN74HC595)
            break; // Check if the LED pin is valid

    if (i == _num_inputs + _num_outputs) {
        printf("Invalid LED. Must be between LED1 and LED14, or use SN74HC595 for all pins.\n");
        return; // Return if the pin is out of range
    } else if (value != 0 && value != 1) {
        printf("Invalid value for led. Must be 0 or 1.\n");
        return; // Return if the status is incorrect
    }

    setShiftRegister(leds - 1, value);
}

void CLPIoT::dWrite(pinout_t pin, bool status) {
    uint8_t cont = 0; // Flag to indicate if the pin is not found
    for (int i = 0; i < _num_outputs; i++, cont++)
        if (_output[i] == pin)
            break; // Increment the counter if the pin is found

    if (cont == _num_outputs) {
        printf("Invalid pin for digital write. Must be between O1 and O7.\n");
        return; // Return if the pin is out of range
    } else if (status != 0 && status != 1) {
        printf("Invalid status for digital write. Must be 0 or 1.\n");
        return; // Return if the status is incorrect
    }

    setShiftRegister(_leds[_num_inputs + cont], status); // Write the state to the LED
    digitalWrite(pin, status); // Set the state of the digital pin
}

void CLPIoT::aWrite(pinout_t pin, uint64_t value) {
    uint8_t cont = 0; // Flag to indicate if the pin is not found
    for (int i = 0; i < _num_outputs; i++, cont++)
        if (_output[i] == pin)
            break;

    if (cont == _num_outputs) {
        printf("Invalid pin for analog write. Must be between O1 and O7.\n");
        return; // Return if the pin is out of range
    } else if (value < 0 || value > _out_duty_cycle) {
        printf("Invalid status for analog write. Must be between 0 or %d.\n", _out_duty_cycle);
        return; // Return if the status is incorrect
    }

    setShiftRegister(_leds[_num_inputs + cont], value > 0 ? HIGH:LOW); // Write the state to the LED
    analogWrite(pin, value); // Set the state of the digital pin
}

int CLPIoT::dRead(pinout_t pin) {
    int cont = 0; // Flag to indicate if the pin is not found
    for (int i = 0; i < _num_inputs; i++, cont++)
        if (_input[i] == pin)
            break;

    if (cont == _num_inputs) {
        printf("Invalid pin for digital read. Must be between I1 and I7.\n");
        return -1; // Return if the pin is out of range
    }
    
    int value = digitalRead(pin); // Read the state of the digital input pin
    setShiftRegister(_leds[cont], value); // Set the state of the shift register*/

    return value; // Return the read value
}

int CLPIoT::aRead(pinout_t pin) {
    int cont = 0; // Flag to indicate if the pin is not found
    for (int i = 0; i < _num_inputs; i++, cont++)
        if (_input[i] == pin)
            break;

    if (cont == _num_inputs) {
        printf("Invalid pin for analog read. Must be between I1 and I7.\n");
        return -1; // Return if the pin is out of range
    }

    int value = analogRead(pin); // Read the state of the digital input pin
    WriteLED(_leds[cont], value > 0? HIGH:LOW); // Set the state of the shift register*/

    return value; // Return the read value
}

//--------------------------------------------------------------------------//
//-------------------------- NFC SETUP AND FUNCTIONS -----------------------//
//--------------------------------------------------------------------------//
void CLPIoT::setNFCAdapter(void){
    if (nfcAdapter != nullptr){
        return; // Avoids creating a duplicated object
    }

    _pn532hsu  = new PN532_HSU(Serial2); // Alocates memory in the Heap for this object and calls its constructor with the given argument
    // The returned argument of both new is a pointer to the object, therefore it is dereferenced in the second new
    nfcAdapter = new NfcAdapter(*_pn532hsu); // * converts the pointer to the object 
    nfcAdapter->begin(); // Initiate the adapter
    
    Serial.print("NFC Adapter Object Created !\n");
}

// // Verify if there's a TAG on the reader. Returns false if there's one (works similar to a debouncer)
// bool CLPIoT::waitTag(uint32_t timeout_ms) {
//     if (!nfcAdapter->tagPresent(timeout_ms)) {
//         _opLocked = false; // TAG's out, lock is open --> Lock is open if tagPresent(timeout_ms) = FALSE
//         // print(1, "No Tag", "center");
//         return false;
//     }
//     return !_opLocked; // TAG's present, lock is closed
// } // When using this function inside of another that is intender to work repeatedly until it works, it is necessary to use a loop,
//   // broken by its return TRUE

// Only detects presence (no debouncer or lock) | Also serves to save the TAG's UID in NfcAdapter class/object
bool CLPIoT::waitTag(uint32_t timeout_ms) {
    return nfcAdapter != nullptr && nfcAdapter->tagPresent(timeout_ms); // Logic AND between these two logic results
    // This also checks if the nfcAdapter was created.
}

bool CLPIoT::eraseNfcTag(void) {
    if (nfcAdapter == nullptr) return false; // Tests if the adapter is OK
    if (!waitTag())
    {
        return false; // If the lock is close, the function is ended
    }

    print(1, "Erasing Tag", "center");
    bool success = nfcAdapter->erase(); // Records an empty NDEF message (TAG must be NDEF formated)
    print(1, success ? "Tag Erased!" : "Error Erasing!", "center");
    delay(500);

    // if (success)
    // {
    //     _opLocked = true; // Cannot erase again until the TAG leaves the reader for t >= timeou_ms
    // }
    // This is only useful with the locking WaitTag
    return success;
}

bool CLPIoT::resetNfcTag(void) {
    if (nfcAdapter == nullptr) return false;
    if (!waitTag())
    {
        return false;
    }

    print(1, "Factory Reset", "center");
    bool success = nfcAdapter->clean(); // TAG is back to factory format
    print(1, success ? "Tag Cleaned!" : "Error Cleaning!", "center");
    delay(500);
    return success;
}

bool CLPIoT::formatNfcTag(void) {
    if (nfcAdapter == nullptr) return false;
    if (!waitTag())
    {
        return false;
    }

    print(1, "Formatting Tag", "center");
    bool success = nfcAdapter->format(); // Formata como NDEF (só Mifare Classic, UID de 4 bytes)
    print(1, success ? "Tag Formatted!" : "Error Formatting", "center");
    delay(500);
    return success;
}

bool CLPIoT::readNfcTag(void) {

    if (nfcAdapter == nullptr){
        return false; // Tests if the nfcAdapter object has a valid pointer and avoids memory issues
    }

    //------- "DEBOUNCER" FOR THE NFC READER -------// --> Not necessary with waitTag()
    // if (!(nfcAdapter->tagPresent(50))){
    //     _tagPresent = false; // TAG is out of the reader
    //     _opLocked = false; // Também libera as operações de escrita/apagamento
    //     return false;
    // }
    // if (_tagPresent){
    //     return false; // If the TAG is still present, it doesn't read it again
    // }

    // _tagPresent = true;
    //----------------------------------------------//

    if (!waitTag())
    {
        return false;
    }

    NfcTag tag = nfcAdapter->read(); // Read the information of the Tag
    String tagId = tag.getUidString(); // Get the UID of the Tag
    strncpy(_tagID, tagId.c_str(), sizeof(_tagID) - 1);
    _tagID[sizeof(_tagID) - 1] = '\0'; // Makes sure the terminator '/0' ends the string

    //------- TAG CONTENT -------//
    _tagDataLen = 0;
    if (tag.hasNdefMessage()) {
        NdefMessage msg = tag.getNdefMessage();
        if (msg.getRecordCount() > 0) {
            NdefRecord rec = msg.getRecord(0);
            size_t len = rec.getPayloadLength();
            if (len <= sizeof(_tagData)) {
                rec.getPayload((uint8_t*)_tagData);
                _tagDataLen = len;
            }
            // if (len <= 35) {                           // 1 byte de status + "en" + até 32 de texto
            //     uint8_t raw[35];
            //     rec.getPayload(raw);
            //     size_t off = 1 + (raw[0] & 0x3F);      // pula o byte de status e o código do idioma
            //     _tagDataLen = len - off;
            //     for (size_t i = 0; i < _tagDataLen; i++) _tagData[i] = raw[off + i] - '0';
            //     }
        }
    }

    print(1, tagId, "center");
    Serial.print("TAG ID: ");
    Serial.print(_tagID);
    Serial.print(" | TAG Data:");
    // for (size_t i = 0; i < _tagDataLen; i++) { Serial.print(_tagData[i]); Serial.print(' '); }
    for (size_t i = 0; i < _tagDataLen; i++) { Serial.print((int)_tagData[i]); Serial.print(' '); }
    Serial.print("\n");
    // _opLocked = true; // If set true, we cannot read and write in the TAG in sequence without removing the TAG for a timeout_ms interval
    return true;
}

// 'const' assures that the memory address and content cannot be altered externally
const char* CLPIoT::getTagID(void){
    return _tagID;
}

const int8_t* CLPIoT::getTagData(void){
    return _tagData;
}

size_t CLPIoT::getTagDataLen(void){
    return _tagDataLen;
}

// Escreve bytes crus (podem conter 0x00) como um registro MIME na TAG
bool CLPIoT::writeNfcTag(const int8_t* data, size_t len){
    if (nfcAdapter == nullptr) return false;
    if (!waitTag()) return false;

    NdefMessage message = NdefMessage();
    message.addMimeMediaRecord("application/x-pnrid", (uint8_t*)data, len);
    // String txt = "";
    // for (size_t i = 0; i < len; i++) txt += (char)('0' + data[i]); // {1,0,0,0,0} -> "10000"
    // message.addTextRecord(txt);

    print(1, "Writing Tag", "center");
    bool success = nfcAdapter->write(message);
    print(1, success ? "Tag Written!" : "Error Writing!", "center");
    delay(500);

    // if (success)
    // {
    //     _opLocked = true; // Cannot write again until the TAG leaves the reader for t >= timeou_ms
    // }
    return success;
}

CLPIoT clpiot = CLPIoT(); // Create an instance of the CLPIoT class
