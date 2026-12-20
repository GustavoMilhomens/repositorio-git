#include <LiquidCrystal.h> // display

int minutos = 0.0;
int segundos = 0.0;
int milisegundos = 0.0;

// LCD pinos: RS=D7, E=D6, D4=D5, D5=D4, D6=D3, D7=D2.
LiquidCrystal lcd(7, 6, 5, 4, 3, 2);

void formatacao_tela() {
  lcd.setCursor(0, 1);

  // === minutos ===
  if (minutos == 0){
    lcd.print("00");
  }
  else{
    lcd.print(minutos);    
  }

  // === segundos ===
  if (segundos == 0){
    lcd.print("00");
  }
  else{
    lcd.print(":");
    lcd.print(segundos);    
  }


  // === milisegundos === 

  if (milisegundos == 0){
    lcd.print("00");
  }
  else{
    lcd.print(":");
    lcd.print(milisegundos);    
  }



}

void setup() {
  lcd.begin(16, 2);
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Contador:");
  lcd.setCursor(0, 1);
  lcd.print("00:00:00");
}

void loop() {
  lcd.setCursor(0, 1);
  lcd.print("00:00");

  while(segundos < 60){
    while(milisegundos < 100){
      formatacao_tela();
      milisegundos += 1;
      
    };

    segundos += 1;
    milisegundos = 0;
    formatacao_tela();
  }

  minutos += 1;
  segundos = 0;
  milisegundos = 0;
  formatacao_tela();



}
                       











