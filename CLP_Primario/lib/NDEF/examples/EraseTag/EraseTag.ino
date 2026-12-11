// Erases a NFC tag by writing an empty NDEF message 

#if 0
  #include <SPI.h>
  #include <PN532_SPI.h>
  #include <PN532.h>
  #include <NfcAdapter.h>

  PN532_SPI pn532spi(SPI, 10);
  NfcAdapter nfc = NfcAdapter(pn532spi);
#elif 1
  #define NDEF_DEBUG

  #include <PN532_HSU.h>
  #include <PN532.h>
  #include <NfcAdapter.h>

  PN532_HSU pn532hsu(Serial1);
  NfcAdapter nfc(pn532hsu);
#else
  #include <Wire.h>
  #include <PN532_I2C.h>
  #include <PN532.h>
  #include <NfcAdapter.h>

  PN532_I2C pn532_i2c(Wire);
  NfcAdapter nfc = NfcAdapter(pn532_i2c);
#endif

void setup(void) {
  Serial.begin(9600);

  Serial.println("NFC Tag Eraser");
  nfc.begin();
}

void loop(void) {
  Serial.println("\nPlace a tag on the NFC reader to erase.");

  while (!nfc.tagPresent());

  bool success = nfc.erase();
  if (success) Serial.println("\nSuccess, tag contains an empty record.");        
  else Serial.println("\nUnable to erase tag.");
}
