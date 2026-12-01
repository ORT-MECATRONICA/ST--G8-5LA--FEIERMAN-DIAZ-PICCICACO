//GRUPO 8: NAIARA CAMILA DIAZ - SOL MEITAL FEIERMAN - JUAN BAUTISTA PICCICCACO

#define LDR 35

void setup() {
  Serial.begin(115200);
  pinMode(LDR,INPUT);
}

void loop() { 
  int val = analogRead(LDR);
  Serial.println(val);
}