// G8 - NAIARA CAMILA DIAZ - SOL MEITAL FEIERMAN - JUAN BAUTISTA PICCICCACO //

#include <Wire.h> // LO USA EL 12C
#include <LiquidCrystal_I2C.h> // LCD

LiquidCrystal_I2C lcd (0x27,16,2); // CREO EL "OBJETO" DE LA PANTALLA

unsigned long TIEMPANT = 0;

bool SIXSEVEN = true;


void setup() {
  // put your setup code here, to run once:

  lcd.init (); // INICIO EL LCD

  lcd.backlight (); // ENCIENDO LAS LUCES DE LCD

  TIEMPANT = millis ();

}

void loop() {
  // put your main code here, to run repeatedly:

  if (millis () - TIEMPANT >= 1500){

    SIXSEVEN = !SIXSEVEN;
    TIEMPANT = millis ();

  }

  if (SIXSEVEN == true) {

    lcd.clear ();
    lcd.setCursor (0, 0);
    lcd.print (" SIXSEVEN 67");
    delay (100);

  }
  else {

    lcd.clear ();
    lcd.setCursor (0, 1);
    lcd.print (" SEVENSIX 76");
    delay (100);

  }
}
