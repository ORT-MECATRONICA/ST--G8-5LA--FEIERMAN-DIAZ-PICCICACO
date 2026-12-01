//GRUPO 8: NAIARA CAMILA DIAZ - SOL MEITAL FEIERMAN - JUAN BAUTISTA PICCICCACO //

#define POTEN 34

void setup() {
  Serial.begin(115200);
  pinMode(POTEN,INPUT);
}

void loop() { 
  int val = analogRead(POTEN);
  Serial.println(val);
}