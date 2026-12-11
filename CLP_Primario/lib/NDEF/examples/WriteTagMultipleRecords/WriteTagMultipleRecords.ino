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

void setup() {
  Serial.begin(9600);

  Serial.println("NDEF Writer");
  nfc.begin();
}

void loop() {
  Serial.println("\nPlace a formatted Mifare Classic NFC tag on the reader.");

  while (!nfc.tagPresent());

  NdefMessage message = NdefMessage();
  message.addTextRecord("Hello, Arduino!");
  message.addUriRecord("http://arduino.cc");
  message.addTextRecord("Goodbye, Arduino!");

  boolean success = nfc.write(message);
  if (success) Serial.println("Success. Try reading this tag with your phone.");
  else Serial.println("Write failed");

  delay(3000);
}
