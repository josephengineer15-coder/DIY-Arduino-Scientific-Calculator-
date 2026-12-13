
#include <Wire.h>
#include <U8g2lib.h>
#include <Keypad.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

// =====================================================
// 1. HARDWARE CONFIGURATION
// =====================================================

U8G2_SSD1306_128X64_NONAME_1_HW_I2C display(
  U8G2_R0, U8X8_PIN_NONE
);

const byte NEXT_PIN = 10;
const byte ENTER_PIN = 11;
const byte MENU_PIN = 12;
const byte BUZZER_PIN = A3;

const byte ROWS = 4;
const byte COLS = 4;

char keys[ROWS][COLS] = {
  {'1','2','3','4'},
  {'5','6','7','8'},
  {'9','0','D','+'},
  {'-','*','/','='}
};

byte rowPins[ROWS] = {5,4,3,2};
byte colPins[COLS] = {6,7,8,9};

Keypad keypad = Keypad(
  makeKeymap(keys), rowPins, colPins, ROWS, COLS
);

// =====================================================
// 2. BUTTON HANDLING
// =====================================================

struct Button {
  byte pin;
  bool previous;
  unsigned long pressedAt;
  bool shortPress;
  bool longPress;
};

Button nextButton = {NEXT_PIN,HIGH,0,false,false};
Button enterButton = {ENTER_PIN,HIGH,0,false,false};
Button menuButton = {MENU_PIN,HIGH,0,false,false};

const unsigned long LONG_PRESS_TIME = 800;
const unsigned long DEBOUNCE_TIME = 35;

void updateButton(Button &b) {
  b.shortPress = false;
  b.longPress = false;

  bool reading = digitalRead(b.pin);

  if (reading != b.previous) {
    delay(DEBOUNCE_TIME);

    reading = digitalRead(b.pin);

    if (reading != b.previous) {
      b.previous = reading;

      if (reading == LOW) {
        b.pressedAt = millis();
      } else {
        if (millis() - b.pressedAt >= LONG_PRESS_TIME)
          b.longPress = true;
        else
          b.shortPress = true;
      }
    }
  }
}

void updateButtons() {
  updateButton(nextButton);
  updateButton(enterButton);
  updateButton(menuButton);
}

void beep() {
  digitalWrite(BUZZER_PIN,HIGH);
  delay(25);
  digitalWrite(BUZZER_PIN,LOW);
}

void errorBeep() {
  digitalWrite(BUZZER_PIN,HIGH);
  delay(100);
  digitalWrite(BUZZER_PIN,LOW);
}

// =====================================================
// 3. DISPLAY HELPERS
// =====================================================

void centered(const char *s, int y) {
  int w = display.getStrWidth(s);
  display.drawStr((128-w)/2,y,s);
}

void drawText(const char *s, int x, int y) {
  display.drawStr(x,y,s);
}

void showMessage(const char *line1, const char *line2) {
  display.firstPage();
  do {
    display.setFont(u8g2_font_6x10_tf);
    centered(line1,25);
    centered(line2,43);
  } while (display.nextPage());
}

// =====================================================
// 4. STARTUP ANIMATION
// =====================================================

unsigned long startTime = 0;
unsigned long lastFrame = 0;

bool startupComplete = false;
bool firstFrame = false;

int spinnerAngle = 0;

void showStartup() {
  if (millis()-startTime >= 8000UL) {
    startupComplete = true;
    return;
  }

  if (firstFrame &&
      millis()-lastFrame < 100UL) {
    return;
  }

  firstFrame = true;
  lastFrame = millis();

  display.firstPage();

  do {
    display.setFont(u8g2_font_6x10_tf);

    centered("CALCULATOR",13);
    centered("BUILT BY JOSEPH",28);
    centered("INITIALIZING...",62);

    int cx = 64;
    int cy = 45;
    int radius = 10;

    display.drawCircle(cx,cy,radius);

    float a = spinnerAngle * 0.0174532925;

    int x = cx + radius*cos(a);
    int y = cy + radius*sin(a);

    display.drawDisc(x,y,3);

  } while (display.nextPage());

  spinnerAngle = (spinnerAngle+30)%360;
}

// =====================================================
// 5. APPLICATION SCREENS
// =====================================================

enum Screen {
  MAIN_MENU,
  COMP_MENU,
  SCI_MENU,
  EQN_MENU,
  BASIC_CALC,
  SCI_CALC,
  EQN_CALC,
  RESULT_SCREEN
};

Screen screen = MAIN_MENU;

int selected = 0;
int scrollOffset = 0;

const char *mainMenu[] = {
  "COMP",
  "EQN"
};

const char *compMenu[] = {
  "Basic Calculation",
  "Scientific Function"
};

const char *sciMenu[] = {
  "Square (x^2)",
  "Cube (x^3)",
  "Power (x^y)",
  "Square Root",
  "Percentage",
  "Sine",
  "Cosine",
  "Tangent"
};

const char *eqnMenu[] = {
  "Linear Equation",
  "Quadratic Equation",
  "Simultaneous Eqn",
  "Cubic Equation"
};

const char *popupMenu[] = {
  "Brackets",
  "Decimal",
  "Fraction",
  "Natural Log ln",
  "Inverse Log e^x"
};

const byte popupCount = 5;

bool popupVisible = false;
int popupSelected = 0;

// =====================================================
// 6. MENU DISPLAY
// =====================================================

void drawMenu(
  const char *title,
  const char *items[],
  byte count
) {
  display.firstPage();

  do {
    display.setFont(u8g2_font_5x8_tf);
    centered(title,9);

    for (byte i=0; i<count; i++) {
      int y = 22 + i*10;

      if (i==selected)
        drawText(">",2,y);

      drawText(items[i],12,y);
    }

  } while (display.nextPage());
}

void drawMainMenu() {
  drawMenu("MAIN MENU",mainMenu,2);
}

void drawCompMenu() {
  drawMenu("COMP MODE",compMenu,2);
}

void drawScientificMenu() {
  drawMenu("SCIENTIFIC FUNCTIONS",sciMenu,8);
}

void drawEquationMenu() {
  drawMenu("EQUATION SOLVERS",eqnMenu,4);
}

// =====================================================
// 7. EXPRESSION STORAGE
// =====================================================

char expression[64] = "";
byte expressionLength = 0;

char resultText[24] = "";
bool hasResult = false;

void clearExpression() {
  expressionLength = 0;
  expression[0] = '\0';
  hasResult = false;
}

void appendChar(char c) {
  if (expressionLength >= 62) {
    errorBeep();
    return;
  }

  expression[expressionLength++] = c;
  expression[expressionLength] = '\0';
  hasResult = false;
}

void appendString(const char *s) {
  byte n = strlen(s);

  if (expressionLength+n >= 63) {
    errorBeep();
    return;
  }

  strcat(expression,s);
  expressionLength += n;
  hasResult = false;
}

void deleteLast() {
  if (expressionLength>0) {
    expression[--expressionLength]='\0';
    hasResult=false;
  }
}

bool isOperator(char c) {
  return c=='+' || c=='-' ||
         c=='*' || c=='/' || c=='^';
}

void insertDecimal() {
  int i=expressionLength-1;

  while (i>=0) {
    if (expression[i]=='.') {
      errorBeep();
      return;
    }

    if (isOperator(expression[i]) ||
        expression[i]=='(') break;

    i--;
  }

  if (expressionLength==0 ||
      isOperator(expression[expressionLength-1]) ||
      expression[expressionLength-1]=='(') {
    appendString("0.");
  } else {
    appendChar('.');
  }
}

void insertBracket() {
  int open=0;
  int close=0;

  for (byte i=0;i<expressionLength;i++) {
    if (expression[i]=='(') open++;
    if (expression[i]==')') close++;
  }

  if (expressionLength==0 ||
      isOperator(expression[expressionLength-1]) ||
      expression[expressionLength-1]=='(') {
    appendChar('(');
  } else if (open>close) {
    appendChar(')');
  } else {
    appendString("*(");
  }
}

// =====================================================
// 8. MATHEMATICAL EXPRESSION PARSER
// =====================================================

const char *p;
bool parserError;

void skipSpaces() {
  while (*p==' ') p++;
}

double parseExpression();
double parseTerm();
double parsePower();
double parseUnary();
double parsePrimary();

double parsePrimary() {
  skipSpaces();

  if (*p=='(') {
    p++;

    double v=parseExpression();
    skipSpaces();

    if (*p!=')') {
      parserError=true;
      return 0;
    }

    p++;
    return v;
  }

  const char *names[] = {
    "ln(","e^(","sqrt(","sin(","cos(","tan("
  };

  for (byte i=0;i<6;i++) {
    byte n=strlen(names[i]);

    if (strncmp(p,names[i],n)==0) {
      p+=n;

      double v=parseExpression();
      skipSpaces();

      if (*p!=')') {
        parserError=true;
        return 0;
      }

      p++;

      switch(i) {
        case 0:
          if (v<=0) parserError=true;
          return log(v);

        case 1:
          return exp(v);

        case 2:
          if (v<0) parserError=true;
          return sqrt(v);

        case 3:
          return sin(v*PI/180.0);

        case 4:
          return cos(v*PI/180.0);

        case 5:
          return tan(v*PI/180.0);
      }
    }
  }

  char *end;
  double v=strtod(p,&end);

  if (end==p) {
    parserError=true;
    return 0;
  }

  p=end;
  return v;
}

double parseUnary() {
  skipSpaces();

  if (*p=='+') {
    p++;
    return parseUnary();
  }

  if (*p=='-') {
    p++;
    return -parseUnary();
  }

  return parsePrimary();
}

double parsePower() {
  double v=parseUnary();

  skipSpaces();

  if (*p=='^') {
    p++;
    double exponent=parsePower();
    v=pow(v,exponent);
  }

  return v;
}

double parseTerm() {
  double v=parsePower();

  while (!parserError) {
    skipSpaces();

    if (*p=='*') {
      p++;
      v*=parsePower();
    } else if (*p=='/') {
      p++;

      double d=parsePower();

      if (d==0) {
        parserError=true;
        return 0;
      }

      v/=d;
    } else {
      break;
    }
  }

  return v;
}

double parseExpression() {
  double v=parseTerm();

  while (!parserError) {
    skipSpaces();

    if (*p=='+') {
      p++;
      v+=parseTerm();
    } else if (*p=='-') {
      p++;
      v-=parseTerm();
    } else {
      break;
    }
  }

  return v;
}

double evaluate(const char *input) {
  p=input;
  parserError=false;

  double answer=parseExpression();

  skipSpaces();

  if (*p!='\0') parserError=true;
  if (isnan(answer) || isinf(answer)) parserError=true;

  return answer;
}

// =====================================================
// 9. RESULT DISPLAY
// =====================================================

void calculate() {
  if (expressionLength==0) {
    errorBeep();
    return;
  }

  double answer=evaluate(expression);

  if (parserError) {
    strcpy(resultText,"Math Error");
    hasResult=true;
    return;
  }

  dtostrf(answer,1,6,resultText);

  byte n=strlen(resultText);

  while (n>0 && resultText[n-1]=='0')
    resultText[--n]='\0';

  if (n>0 && resultText[n-1]=='.')
    resultText[n-1]='\0';

  if (strcmp(resultText,"-0")==0)
    strcpy(resultText,"0");

  hasResult=true;
}

// =====================================================
// 10. BASIC CALCULATOR DISPLAY
// =====================================================

void drawBasicCalculator() {
  display.firstPage();

  do {
    display.setFont(u8g2_font_5x8_tf);

    centered("BASIC CALCULATOR",8);

    display.drawHLine(0,11,128);

    drawText(expression,2,25);

    if (hasResult) {
      display.drawHLine(0,32,128);
      drawText("RESULT:",2,44);
      drawText(resultText,2,57);
    } else {
      drawText("NEXT: navigation",2,43);
      drawText("ENTER: back",2,55);
    }

    if (popupVisible) {
      display.drawBox(0,12,128,51);
      display.setDrawColor(0);
      display.setFont(u8g2_font_5x8_tf);

      for (byte i=0;i<popupCount;i++) {
        int y=22+i*9;

        if (i==popupSelected)
          drawText(">",3,y);

        drawText(popupMenu[i],12,y);
      }

      display.setDrawColor(1);
    }

  } while (display.nextPage());
}

// =====================================================
// 11. SCIENTIFIC CALCULATOR
// =====================================================

byte scientificFunction=0;
byte scientificStage=0;

double scientificX=0;
double scientificY=0;

char scientificInput[20]="";
byte scientificLength=0;

void clearScientificInput() {
  scientificLength=0;
  scientificInput[0]='\0';
}

void addScientificInput(char c) {
  if (scientificLength<18) {
    scientificInput[scientificLength++]=c;
    scientificInput[scientificLength]='\0';
  }
}

double scientificAnswer() {
  double x=scientificX;
  double y=scientificY;

  switch(scientificFunction) {
    case 0: return x*x;
    case 1: return x*x*x;
    case 2: return pow(x,y);
    case 3: return sqrt(x);
    case 4: return x/100.0;
    case 5: return sin(x*PI/180.0);
    case 6: return cos(x*PI/180.0);
    case 7: return tan(x*PI/180.0);
  }

  return 0;
}

void drawScientificInput() {
  display.firstPage();

  do {
    display.setFont(u8g2_font_6x10_tf);

    centered(sciMenu[scientificFunction],12);

    drawText("Enter value:",2,30);
    drawText(scientificInput,2,45);

    if (scientificFunction==2 && scientificStage==1)
      drawText("Enter exponent",2,59);

    if (scientificStage==2)
      drawText("Press ENTER",2,59);

  } while (display.nextPage());
}

void drawScientificResult(double answer) {
  char buffer[24];

  dtostrf(answer,1,5,buffer);

  display.firstPage();

  do {
    display.setFont(u8g2_font_6x10_tf);
    centered("SCIENTIFIC RESULT",15);
    centered(buffer,37);
    centered("ENTER: back",59);

  } while (display.nextPage());
}

// =====================================================
// 12. EQUATION SOLVERS
// =====================================================

byte equationType=0;
byte coefficientIndex=0;
byte coefficientCount=0;

double coefficients[4]={0,0,0,0};
double equationAnswer=0;

char coefficientInput[18]="";
byte coefficientLength=0;

double cubicRoot=0;

void clearCoefficientInput() {
  coefficientLength=0;
  coefficientInput[0]='\0';
}

void addCoefficientChar(char c) {
  if (coefficientLength<15) {
    coefficientInput[coefficientLength++]=c;
    coefficientInput[coefficientLength]='\0';
  }
}

void solveEquation() {
  double a=coefficients[0];
  double b=coefficients[1];
  double c=coefficients[2];
  double d=coefficients[3];

  equationAnswer=0;

  if (equationType==0) {
    // ax + b = 0
    if (a==0) return;
    equationAnswer=-b/a;
  }

  else if (equationType==1) {
    // ax^2 + bx + c = 0
    double discriminant=b*b-4*a*c;

    if (a==0 || discriminant<0) return;

    equationAnswer=(-b+sqrt(discriminant))/(2*a);
  }

  else if (equationType==2) {
    // ax + by = c
    // dx + ey = f
    double e=coefficients[3];
    double f=coefficients[4];

    double determinant=a*e-b*d;

    if (determinant==0) return;

    equationAnswer=(c*e-b*f)/determinant;
  }

  else if (equationType==3) {
    // ax^3 + bx^2 + cx + d = 0
    // Newton iteration for one real root.
    if (a==0) return;

    double x=1.0;

    for (byte i=0;i<30;i++) {
      double fx=a*x*x*x+b*x*x+c*x+d;
      double dx=3*a*x*x+2*b*x+c;

      if (fabs(dx)<0.000001) break;

      x=x-fx/dx;
    }

    equationAnswer=x;
  }
}

void startEquation() {
  coefficientIndex=0;
  clearCoefficientInput();

  if (equationType==0) coefficientCount=2;
  if (equationType==1) coefficientCount=3;
  if (equationType==2) coefficientCount=6;
  if (equationType==3) coefficientCount=4;

  screen=EQN_CALC;
}

void drawEquationInput() {
  char label[25];

  display.firstPage();

  do {
    display.setFont(u8g2_font_5x8_tf);

    centered("EQUATION SOLVER",9);

    if (equationType==0) {
      if (coefficientIndex==0)
        strcpy(label,"Enter coefficient a:");
      else
        strcpy(label,"Enter coefficient b:");
    }

    else if (equationType==1) {
      if (coefficientIndex==0)
        strcpy(label,"Enter coefficient a:");
      else if (coefficientIndex==1)
        strcpy(label,"Enter coefficient b:");
      else
        strcpy(label,"Enter coefficient c:");
    }

    else if (equationType==2) {
      strcpy(label,"Enter a,b,c,d,e,f:");
    }

    else {
      if (coefficientIndex==0)
        strcpy(label,"Enter coefficient a:");
      else if (coefficientIndex==1)
        strcpy(label,"Enter coefficient b:");
      else if (coefficientIndex==2)
        strcpy(label,"Enter coefficient c:");
      else
        strcpy(label,"Enter coefficient d:");
    }

    drawText(label,2,28);
    drawText(coefficientInput,2,45);

    centered("ENTER: next coefficient",60);

  } while (display.nextPage());
}

void showEquationResult() {
  char buffer[24];

  dtostrf(equationAnswer,1,5,buffer);

  display.firstPage();

  do {
    display.setFont(u8g2_font_5x8_tf);

    centered("EQUATION RESULT",12);
    centered("Calculated x:",30);
    centered(buffer,45);
    centered("ENTER: back",61);

  } while (display.nextPage());
}

// =====================================================
// 13. MENU NAVIGATION
// =====================================================

void moveSelection(byte count) {
  selected++;

  if (selected>=count)
    selected=0;

  beep();
}

void enterMainSelection() {
  if (selected==0) {
    screen=COMP_MENU;
  } else {
    screen=EQN_MENU;
  }

  selected=0;
  beep();
}

void enterCompSelection() {
  if (selected==0) {
    clearExpression();
    popupVisible=false;
    screen=BASIC_CALC;
  } else {
    screen=SCI_MENU;
  }

  selected=0;
  beep();
}

void enterScientificSelection() {
  scientificFunction=selected;
  scientificStage=0;
  clearScientificInput();
  screen=SCI_CALC;
  beep();
}

void enterEquationSelection() {
  equationType=selected;
  startEquation();
  beep();
}

// =====================================================
// 14. BASIC CALCULATOR INPUT
// =====================================================

bool zeroHeld=false;
unsigned long zeroPressedAt=0;

void handleBasicKey(char key) {
  if (key=='D') {
    deleteLast();
    beep();
  }

  else if (key=='=') {
    calculate();
    beep();
  }

  else if (key>='0' && key<='9') {
    appendChar(key);
    beep();
  }

  else if (key=='+' || key=='-' ||
           key=='*' || key=='/') {
    appendChar(key);
    beep();
  }
}

void handlePopupSelection() {
  switch(popupSelected) {
    case 0:
      insertBracket();
      break;

    case 1:
      insertDecimal();
      break;

    case 2:
      appendChar('/');
      break;

    case 3:
      appendString("ln(");
      break;

    case 4:
      appendString("e^(");
      break;
  }

  popupVisible=false;
  beep();
}

// =====================================================
// 15. SCIENTIFIC INPUT HANDLING
// =====================================================

void handleScientificKey(char key) {
  if (key=='D') {
    if (scientificLength>0) {
      scientificInput[--scientificLength]='\0';
    }
    return;
  }

  if (key>='0' && key<='9') {
    addScientificInput(key);
    return;
  }

  if (key=='-' && scientificLength==0) {
    addScientificInput('-');
    return;
  }

  if (key=='+' || key=='-' || key=='*' ||
      key=='/' || key=='.') {
    addScientificInput(key);
  }
}

void acceptScientificInput() {
  if (scientificLength==0) return;

  double value=atof(scientificInput);

  if (scientificFunction==2 && scientificStage==0) {
    scientificX=value;
    scientificStage=1;
    clearScientificInput();
    return;
  }

  if (scientificFunction==2) {
    scientificY=value;
  } else {
    scientificX=value;
  }

  double answer=scientificAnswer();

  if (isnan(answer) || isinf(answer)) {
    errorBeep();
    return;
  }

  drawScientificResult(answer);
  scientificStage=2;
}

// =====================================================
// 16. EQUATION INPUT HANDLING
// =====================================================

void acceptCoefficient() {
  if (coefficientLength==0) return;

  coefficients[coefficientIndex]=atof(coefficientInput);

  coefficientIndex++;

  clearCoefficientInput();

  if (coefficientIndex>=coefficientCount) {
    if (equationType==2) {
      // Simultaneous equation:
      // ax + by = c
      // dx + ey = f
      double a=coefficients[0];
      double b=coefficients[1];
      double c=coefficients[2];
      double d=coefficients[3];
      double e=coefficients[4];
      double f=coefficients[5];

      double determinant=a*e-b*d;

      display.firstPage();

      do {
        display.setFont(u8g2_font_5x8_tf);

        centered("SIMULTANEOUS RESULT",12);

        if (determinant==0) {
          centered("No unique solution",35);
        } else {
          char bx[20],by[20];

          dtostrf((c*e-b*f)/determinant,1,4,bx);
          dtostrf((a*f-c*d)/determinant,1,4,by);

          drawText("x =",2,32);
          drawText(bx,25,32);

          drawText("y =",2,46);
          drawText(by,25,46);
        }

        centered("ENTER: back",61);

      } while (display.nextPage());

      screen=RESULT_SCREEN;
      return;
    }

    solveEquation();
    screen=RESULT_SCREEN;
  }
}

// =====================================================
// 17. SCREEN DRAWING
// =====================================================

void drawCurrentScreen() {
  switch(screen) {
    case MAIN_MENU:
      drawMainMenu();
      break;

    case COMP_MENU:
      drawCompMenu();
      break;

    case SCI_MENU:
      drawScientificMenu();
      break;

    case EQN_MENU:
      drawEquationMenu();
      break;

    case BASIC_CALC:
      drawBasicCalculator();
      break;

    case SCI_CALC:
      drawScientificInput();
      break;

    case EQN_CALC:
      drawEquationInput();
      break;

    case RESULT_SCREEN:
      if (equationType==2) {
        // Simultaneous result was already drawn.
      } else {
        showEquationResult();
      }
      break;
  }
}

// =====================================================
// 18. SETUP
// =====================================================

void setup() {
  pinMode(NEXT_PIN,INPUT_PULLUP);
  pinMode(ENTER_PIN,INPUT_PULLUP);
  pinMode(MENU_PIN,INPUT_PULLUP);

  pinMode(BUZZER_PIN,OUTPUT);
  digitalWrite(BUZZER_PIN,LOW);

  keypad.setDebounceTime(50);
  keypad.setHoldTime(600);

  Wire.begin();

  display.setI2CAddress(0x3C*2);
  display.begin();
  display.setPowerSave(0);

  display.setFont(u8g2_font_6x10_tf);

  startTime=millis();
  lastFrame=0;
  firstFrame=false;

  screen=MAIN_MENU;
  selected=0;
}

// =====================================================
// 19. MAIN LOOP
// =====================================================

void loop() {
  updateButtons();

  if (!startupComplete) {
    showStartup();
    return;
  }

  // -----------------------------------------------
  // NEXT BUTTON
  // -----------------------------------------------

  if (nextButton.shortPress) {
    switch(screen) {
      case MAIN_MENU:
      case COMP_MENU:
      case EQN_MENU:
      case SCI_MENU:
        moveSelection(
          screen==MAIN_MENU ? 2 :
          screen==COMP_MENU ? 2 :
          screen==EQN_MENU ? 4 : 8
        );
        break;

      case BASIC_CALC:
        if (popupVisible) {
          popupSelected=(popupSelected+1)%popupCount;
          beep();
        }
        break;

      default:
        break;
    }
  }

  // -----------------------------------------------
  // ENTER BUTTON
  // -----------------------------------------------

  if (enterButton.shortPress) {
    switch(screen) {
      case MAIN_MENU:
        enterMainSelection();
        break;

      case COMP_MENU:
        enterCompSelection();
        break;

      case SCI_MENU:
        enterScientificSelection();
        break;

      case EQN_MENU:
        enterEquationSelection();
        break;

      case BASIC_CALC:
        if (popupVisible) {
          handlePopupSelection();
        } else {
          screen=COMP_MENU;
          selected=0;
        }
        break;

      case SCI_CALC:
        if (scientificStage==2) {
          screen=SCI_MENU;
          selected=0;
        } else {
          acceptScientificInput();
        }
        break;

      case EQN_CALC:
        acceptCoefficient();
        break;

      case RESULT_SCREEN:
        screen=EQN_MENU;
        selected=0;
        break;
    }

    beep();
  }

  // -----------------------------------------------
  // LONG ENTER = BACK
  // -----------------------------------------------

  if (enterButton.longPress) {
    switch(screen) {
      case COMP_MENU:
      case EQN_MENU:
        screen=MAIN_MENU;
        selected=0;
        break;

      case SCI_MENU:
        screen=COMP_MENU;
        selected=1;
        break;

      case BASIC_CALC:
        if (popupVisible)
          popupVisible=false;
        else
          screen=COMP_MENU;
        break;

      case SCI_CALC:
        screen=SCI_MENU;
        selected=0;
        break;

      case EQN_CALC:
        screen=EQN_MENU;
        selected=0;
        break;

      case RESULT_SCREEN:
        screen=EQN_MENU;
        selected=0;
        break;

      default:
        break;
    }

    beep();
  }

  // -----------------------------------------------
  // FUNCTION BUTTON / POPUP
  // -----------------------------------------------

  if (menuButton.shortPress &&
      screen==BASIC_CALC) {
    popupVisible=!popupVisible;
    popupSelected=0;
    beep();
  }

  // -----------------------------------------------
  // KEYPAD
  // -----------------------------------------------

  char key=keypad.getKey();

  if (key) {
    if (screen==BASIC_CALC && !popupVisible) {
      handleBasicKey(key);
    }

    else if (screen==SCI_CALC &&
             scientificStage<2) {
      handleScientificKey(key);
    }

    else if (screen==EQN_CALC) {
      if (key=='D') {
        if (coefficientLength>0)
          coefficientInput[--coefficientLength]='\0';
      } else if ((key>='0' && key<='9') ||
                 key=='-' || key=='.') {
        addCoefficientChar(key);
      }
    }
  }

  // -----------------------------------------------
  // LONG ZERO = DECIMAL POINT
  // -----------------------------------------------

  if (screen==BASIC_CALC && !popupVisible) {
    bool zeroDown=false;

    for (byte i=0;i<LIST_MAX;i++) {
      if (keypad.key[i].kchar=='0' &&
          keypad.key[i].kstate==HOLD) {
        zeroDown=true;
      }
    }

    if (zeroDown && !zeroHeld) {
      zeroHeld=true;
      zeroPressedAt=millis();
    }

    if (!zeroDown && zeroHeld) {
      if (millis()-zeroPressedAt>=600) {
        if (expressionLength>0 &&
            expression[expressionLength-1]=='0') {
          deleteLast();
          insertDecimal();
        }
      }

      zeroHeld=false;
    }
  }

  // -----------------------------------------------
  // UPDATE DISPLAY
  // -----------------------------------------------

  drawCurrentScreen();
}
