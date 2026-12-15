#include <EEPROM.h>
#include <LiquidCrystal.h>
#include <math.h>

#include "servo.h"
#include "utils.h"

void animation(int type);
void lcdbegin();

struct Config {
  int elo;
  char ssid[32];
  int streak;
  int wins;
  int losses;
  int draws;
  int games;
};

Config config;
const int STOCKFISH_ELO[] = {
  400, 600, 800, 1000, 1150, 1300, 1450, 1600,
  1750, 1900, 2050, 2200, 2350, 2500, 2650
};
const int STOCKFISH_LEVELS = sizeof(STOCKFISH_ELO) / sizeof(STOCKFISH_ELO[0]);
const int DEFAULT_ELO = 400;
const int MIN_ELO = 100;
const int MAX_ELO = 3000;

int clampElo(int elo) {
  return constrain(elo, MIN_ELO, MAX_ELO);
}

int getKFactor(int elo) {
  if (elo < 1400)
    return 40;
  if (elo <= 2100)
    return 20;
  return 10;
}

int getStockfishLevel(int elo) {
  int level = 1;
  int distance = abs(STOCKFISH_ELO[0] - elo);

  for (int i = 1; i < STOCKFISH_LEVELS; i++) {
    int currentDistance = abs(STOCKFISH_ELO[i] - elo);
    if (currentDistance < distance) {
      level = i + 1;
      distance = currentDistance;
    }
  }

  return level;
}

int calculateNewElo(int userElo, int stockfishLevel, float score) {
  int botElo = STOCKFISH_ELO[constrain(stockfishLevel, 1, STOCKFISH_LEVELS) - 1];
  float expectedScore = 1.0 / (1.0 + pow(10.0, (botElo - userElo) / 400.0));
  float newElo = userElo + getKFactor(userElo) * (score - expectedScore);
  return clampElo((int)(newElo + 0.5));
}

extern int stockfish;

int getGameStockfishLevel() {
  switch (stockfish) {
  case 1:
    return getStockfishLevel(config.elo);
  case 2:
    return 5;
  case 3:
    return 8;
  case 4:
    return 12;
  case 5:
    return 15;
  default:
    return 0;
  }
}

void updateEloFromResult(float score) {
  int stockfishLevel = getGameStockfishLevel();
  if (stockfishLevel > 0) {
    config.elo = calculateNewElo(config.elo, stockfishLevel, score);
    EEPROM.put(0, config);
  }
}

bool normalizeElo() {
  int previousElo = config.elo;
  if (config.elo >= 1 && config.elo <= STOCKFISH_LEVELS) {
    config.elo = STOCKFISH_ELO[config.elo - 1];
  } else if (config.elo < MIN_ELO || config.elo > MAX_ELO) {
    config.elo = DEFAULT_ELO;
  }
  return config.elo != previousElo;
}

Square T[8][8] = {};
Square T0 = {};
int addr = sizeof(config);
int addr0 = addr + sizeof(S);
String ip;
String ip0;

int value1 = 0;
int value2 = 0;
int click = 0;
int prevent = 0;

int x0 = 0;
int y0 = 0;
int z0 = 0;
int x = 0;
int y = 0;
int z = 0;

int r = 0;
int e = 0;
int f = 0;
int s = 0;
int l = 0;

String input = "";
int page = -2;
int status = 0;
int confirm = 0;
int yes = 0;
int size = 0;
int length = 0;
int editing = 0;
int year = 0;

char wifis[10][32];
char tssid[32] = "";
int redirect = 0;
int scanning = 0;
bool connected = false;
int stockfish = 0;
bool ble = false;

unsigned long gap = 0;
char code[7] = "";
char comment[100] = "";
char history[6][19];
int playing = -1;
unsigned long timer = 0;

void ditch() {
  const char *settings[] = {
      "Turn: ", "Move: ", "Down: ", "Try", "Save", "Exit"};

  const int numItems = sizeof(settings) / sizeof(settings[0]);

  if (!editing) {
    T0 = S0;
    editing = 1;
  }

  y = constrain(y, 0, numItems - 1);

  char square[3] = "";
  int range[4] = {1, 5, 10, 20};

  lcd.setCursor(7, 0);
  lcd.print("Ditch");
  lcd.setCursor(18, 0);
  if (range[r] < 10) {
    lcd.print(" ");
    lcd.print(range[r]);
  } else
    lcd.print(range[r]);

  static int start = 0;
  if (y < start) {
    start = y;
  } else if (y >= start + 3) {
    start = y - 2;
  }

  int end = min(start + 3, numItems);

  if (start > 0) {
    lcd.setCursor(19, 1);
    lcd.write(byte(1));
  } else {
    lcd.setCursor(19, 1);
    lcd.print(" ");
  }

  if (end < numItems) {
    lcd.setCursor(19, 3);
    lcd.write(byte(0));
  } else {
    lcd.setCursor(19, 3);
    lcd.print(" ");
  }

  if (T0.turn < 0)
    T0.turn = 90;
  if (T0.move < 0)
    T0.move = 0;
  if (T0.down < 0)
    T0.down = 0;

  for (int i = start; i < end; i++) {
    int row = i - start + 1;
    lcd.setCursor(0, row);

    if (i == y)
      lcd.print("> ");
    else
      lcd.print("  ");

    char buffer[18];
    snprintf(buffer, sizeof(buffer), "%-17.17s", settings[i]);
    lcd.print(buffer);

    lcd.setCursor(strlen(settings[i]) + 2, i - start + 1);
    if (strcmp(settings[i], "Turn: ") == 0) {
      if (i == y && x != x0) {
        T0.turn += range[r] * (x - x0);
        if (T0.turn < 0)
          T0.turn = 180;
        if (T0.turn > 180)
          T0.turn = 0;
        x = x0 = 0;
      }

      lcd.print("<");
      lcd.print(T0.turn);
      lcd.print(">");
    }

    if (strcmp(settings[i], "Move: ") == 0) {
      if (i == y && x != x0) {
        T0.move += range[r] * (x - x0);
        if (T0.move < 0)
          T0.move = 180;
        if (T0.move > 180)
          T0.move = 0;
        x = x0 = 0;
      }

      lcd.print("<");
      lcd.print(T0.move);
      lcd.print(">");
    }

    if (strcmp(settings[i], "Down: ") == 0) {
      if (i == y && x != x0) {
        T0.down += range[r] * (x - x0);
        T0.down = constrain(T0.down, 0, 150);
        x = x0 = 0;
      }

      lcd.print("<");
      lcd.print(T0.down * 100);
      lcd.print(">");
    }

    if (strcmp(settings[i], "Save") == 0) {
      if (S0.turn == T0.turn && S0.move == T0.move && S0.down == T0.down)
        lcd.print("d");
      else
        lcd.print(" ");
    }
  }

  if (click) {
    click = 0;
    prevent = 1;
    if (y == numItems - 3) {
      reset();
      turn(T0.turn);
      move(T0.move);
      down(T0.down * 100);
    } else if (y == numItems - 2) {
      S0 = T0;
      EEPROM.put(addr0, S0);
    } else if (y == numItems - 1) {
      page = redirect;
      x = x0 = 0;
      y = y0 = 2;
      reset();
      editing = 0;
      lcd.clear();
      delay(100);
    } else {
      r++;
      if (r > 3)
        r = 0;
    }
   }
}

void calibration() {
  lcd.setCursor(4, 0);
  lcd.print("Calibration");

  int ms[4] = {100, 200, 500, 1000};
  if (x != x0 && e) {
    if (x > 4)
      x = 0;
    if (x < 0)
      x = 4;

    f = x;
  }

  if (f < 4) {
    lcd.setCursor(6, 2);
    lcd.print(e ? "<" : " ");
    lcd.print(ms[f]);
    if (e)
      lcd.print(">");
    lcd.print(" ms   ");
  } else {
    lcd.setCursor(6, 2);
    lcd.print(" <Exit>  ");
  }

  if (y != y0 && f < 4) {
    y = constrain(y, -1, 1);

    if (y == 1) {
      down(ms[f]);
    }
    if (y == -1) {
      up(ms[f]);
    }

    y = y0 = 0;
  }

  if (click) {
    click = 0;
    prevent = 1;
    if (x < 4) {
      if (e)
        e = 0;
      else
        e = 1;
    } else {
      page = redirect;
      e = f = 0;
      x = x0 = 0;
      y = y0 = 1;
      lcd.clear();
      delay(100);
    }
  }
}

void squares() {
  const char *settings[] = {
      "Square: ", "Turn: ", "Move: ", "Down: ", "Try", "Save", "Exit"};

  const int numItems = sizeof(settings) / sizeof(settings[0]);

  if (!editing) {
    memcpy(T, S, sizeof(S));
    editing = 1;
  }

  y = constrain(y, 0, numItems - 1);

  char square[3] = "";
  int range[4] = {1, 5, 10, 20};

  lcd.setCursor(6, 0);
  lcd.print("Squares");
  lcd.setCursor(18, 0);
  if (range[r] < 10) {
    lcd.print(" ");
    lcd.print(range[r]);
  } else
    lcd.print(range[r]);

  static int start = 0;
  if (y < start) {
    start = y;
  } else if (y >= start + 3) {
    start = y - 2;
  }

  int end = min(start + 3, numItems);

  if (start > 0) {
    lcd.setCursor(19, 1);
    lcd.write(byte(1));
  } else {
    lcd.setCursor(19, 1);
    lcd.print(" ");
  }

  if (end < numItems) {
    lcd.setCursor(19, 3);
    lcd.write(byte(0));
  } else {
    lcd.setCursor(19, 3);
    lcd.print(" ");
  }

  if (T[7 - z][z0].turn < 0)
    T[7 - z][z0].turn = 90;
  if (T[7 - z][z0].move < 0)
    T[7 - z][z0].move = 0;
  if (T[7 - z][z0].down < 0)
    T[7 - z][z0].down = 0;

  for (int i = start; i < end; i++) {
    int row = i - start + 1;
    lcd.setCursor(0, row);

    if (i == y)
      lcd.print("> ");
    else
      lcd.print("  ");

    char buffer[18];
    snprintf(buffer, sizeof(buffer), "%-17.17s", settings[i]);
    lcd.print(buffer);

    lcd.setCursor(strlen(settings[i]) + 2, i - start + 1);
    if (strcmp(settings[i], "Square: ") == 0) {
      if (i == y && x != x0) {
        if (s == 1)
          z0 += (x - x0);
        else
          z += (x - x0);

        if (z < 0) {
          z = 7;
          if (s == 0)
            z0--;
        }
        if (z > 7) {
          z = 0;
          if (s == 0)
            z0++;
        }
        if (z0 < 0)
          z0 = 7;
        if (z0 > 7)
          z0 = 0;

        x = x0 = 0;
      }

      square[0] = char('a' + z0);
      square[1] = char('1' + 7 - (7 - z));
      square[2] = '\0';

      switch (s) {
      case 0:
        lcd.print("<");
        lcd.print(square);
        lcd.print(">");
        break;
      case 1:
        lcd.print("<");
        lcd.print(square[0]);
        lcd.print(">");
        lcd.print(square[1]);
        break;
      case 2:
        lcd.print(square[0]);
        lcd.print("<");
        lcd.print(square[1]);
        lcd.print(">");
        break;
      }
    }

    if (strcmp(settings[i], "Turn: ") == 0) {
      if (i == y && x != x0) {
        T[7 - z][z0].turn += range[r] * (x - x0);
        if (T[7 - z][z0].turn < 0)
          T[7 - z][z0].turn = 180;
        if (T[7 - z][z0].turn > 180)
          T[7 - z][z0].turn = 0;
        x = x0 = 0;
      }

      lcd.print("<");
      lcd.print(T[7 - z][z0].turn);
      lcd.print(">");
    }

    if (strcmp(settings[i], "Move: ") == 0) {
      if (i == y && x != x0) {
        T[7 - z][z0].move += range[r] * (x - x0);
        if (T[7 - z][z0].move < 0)
          T[7 - z][z0].move = 180;
        if (T[7 - z][z0].move > 180)
          T[7 - z][z0].move = 0;
        x = x0 = 0;
      }

      lcd.print("<");
      lcd.print(T[7 - z][z0].move);
      lcd.print(">");
    }

    if (strcmp(settings[i], "Down: ") == 0) {
      if (i == y && x != x0) {
        T[7 - z][z0].down += range[r] * (x - x0);
        T[7 - z][z0].down = constrain(T[7 - z][z0].down, 0, 150);
        x = x0 = 0;
      }

      lcd.print("<");
      lcd.print(T[7 - z][z0].down * 100);
      lcd.print(">");
    }

    if (strcmp(settings[i], "Save") == 0) {
      if (memcmp(S, T, sizeof(S)) == 0)
        lcd.print("d");
      else
        lcd.print(" ");
    }
  }

  if (click) {
    click = 0;
    prevent = 1;
    if (y == numItems - 3) {
      reset();
      turn(T[7 - z][z0].turn);
      move(T[7 - z][z0].move);
      down(T[7 - z][z0].down * 100);
    } else if (y == numItems - 2) {
      memcpy(S, T, sizeof(T));
      EEPROM.put(addr, S);
    } else if (y == numItems - 1) {
      page = redirect;
      y = x = 0;
      y0 = x0 = 0;
      reset();
      editing = 0;
      lcd.clear();
      delay(100);
    } else if (y == 0) {
      s++;
      if (s > 2)
        s = 0;
    } else {
      r++;
      if (r > 3)
        r = 0;
    }
  }
}

void ipaddress() {
  if (input == "invalid ip") {
    lcd.noCursor();
    lcd.setCursor(2, 0);
    lcd.print("     Invalid!     ");
    input = "";
    delay(1000);
  }

  if (input == "valid ip") {
    lcd.noCursor();
    lcd.clear();
    delay(100);
    lcd.setCursor(7, 1);
    lcd.print("Saved!");
    delay(1000);
    ip = ip0;
    page = redirect;
    x = x0 = 0;
    y = y0 = 3;
    editing = 0;
    input = "";
    lcd.clear();
  } else {
    if (!editing) {
      ip0 = ip;
      editing = 1;
      y = y0 = 1;
      x = x0 = 0;
    }

    lcd.setCursor(2, 0);
    lcd.print(ip0);
    for (int i = 0; i < 16 - ip0.length(); i++)
      lcd.print(" ");

    lcd.setCursor(5, 2);
    lcd.print("1234567890");
    lcd.setCursor(1, 3);
    lcd.print("CANCEL . DEL ENTER");

    if (y != y0) {
      x = 0;
    }

    y = constrain(y, 0, 1);
    lcd.cursor();
    switch (y) {
      case 0:
      if (x > 9)
        x = 0;
      if (x < 0)
        x = 9;
      lcd.setCursor(5 + x, 2);
      break;
    case 1:
      x = constrain(x, 0, 3);
      switch (x) {
      case 0:
        lcd.setCursor(1, 3);
        break;
      case 1:
        lcd.setCursor(8, 3);
        break;
      case 2:
        lcd.setCursor(10, 3);
        break;
      case 3:
        lcd.setCursor(14, 3);
        break;
      }
      break;
    }
    delay(150);
  }

  if (click) {
    click = 0;
    prevent = 1;
    switch (y) {
    case 0:
      if (ip0.length() < 16) {
        int val = x + 1;
        if (val == 10)
          val = 0;
        ip0 += String(val);
      }
      break;
    case 1:
      switch (x) {
      case 0:
        page = redirect;
        x = x0 = 0;
        y = y0 = 3;
        editing = 0;
        input = "";
        lcd.noCursor();
        lcd.clear();
        delay(100);
        break;
      case 1:
        if (ip0.length() < 16)
          ip0 += '.';
        break;
      case 2:
        if (ip0.length() > 0)
          ip0.remove(ip0.length() - 1);
        break;
      case 3:
        if (ip0.length() < 7)
          input = "invalid ip";
        else
          Serial1.println("ip " + ip0);
        break;
      }
      break;
    }
  }
}

void debug() {
  struct MenuItem {
    const char *label;
    int page;
  };

  const MenuItem settings[] = {
      {"Squares", -5}, {"Calibration", -6}, {"Ditch", -7}, {"IP Address", -8}, {"Exit", 0}};

  const int numItems = sizeof(settings) / sizeof(settings[0]);

  y = constrain(y, 0, numItems - 1);

  lcd.setCursor(8, 0);
  lcd.print("Debug");

  static int start = 0;
  if (y < start) {
    start = y;
  } else if (y >= start + 3) {
    start = y - 2;
  }

  int end = min(start + 3, numItems);

  if (start > 0) {
    lcd.setCursor(19, 1);
    lcd.write(byte(1));
  } else {
    lcd.setCursor(19, 1);
    lcd.print(" ");
  }

  if (end < numItems) {
    lcd.setCursor(19, 3);
    lcd.write(byte(0));
  } else {
    lcd.setCursor(19, 3);
    lcd.print(" ");
  }

  for (int i = start; i < end; i++) {
    int row = i - start + 1;
    lcd.setCursor(0, row);

    if (i == y)
      lcd.print("> ");
    else
      lcd.print("  ");

    char buffer[18];
    snprintf(buffer, sizeof(buffer), "%-17.17s", settings[i].label);
    lcd.print(buffer);
  }

  if (click) {
    click = 0;
    prevent = 1;
    if (settings[y].page) {
      redirect = -4;
      page = settings[y].page;
      x = x0 = 0;
      y = y0 = 0;
      lcd.clear();
      delay(100);
    } else if (y == numItems - 1) {
      page = redirect = 4;
      x = x0 = 0;
      y = y0 = 2;
      lcd.clear();
      delay(100);
    }
  }
}

void credits() {
  const char *credits[] = {
    "Giovanni Montagna", "Matteo Geusa",   "Samuele Putignani",
    "Lorenzo Afrune", "Camilla Torresin", "Paola Candido",
    "Alessandro Meraglia", "Giulia Levanto", "    >----------<    ",
    "Niccolo' Amato", "Andrea Mangia", "       <Exit>       "
  };

  const int numItems = sizeof(credits) / sizeof(credits[0]);

  y = constrain(y, 1, numItems - 2);

  lcd.setCursor(6, 0);
  lcd.print("Credits");

  int start = numItems - 1 == y ? max(0, y - 2) : max(0, y - 1);
  int end = min(start + 3, numItems);

  if (start > 0) {
    lcd.setCursor(19, 1);
    lcd.write(byte(1));
  } else {
    lcd.setCursor(19, 1);
    lcd.print(" ");
  }

  if (end < numItems) {
    lcd.setCursor(19, 3);
    lcd.write(byte(0));
  } else {
    lcd.setCursor(19, 3);
    lcd.print(" ");
  }

  for (int i = start; i < end; i++) {
    lcd.setCursor(0, i - start + 1);

    char buffer[20];
    snprintf(buffer, sizeof(buffer), "%-19.19s", credits[i]);
    lcd.print(buffer);
  }

  if (click) {
    click = 0;
    prevent = 1;
    page = redirect;
    x = x0 = 0;
    y = y0 = 0;
    lcd.clear();
    delay(100);
  }
}

void wifi() {
  if (input == "connected") {
    lcd.clear();
    delay(100);
    lcd.setCursor(5, 1);
    lcd.print("Connected!");
    x = x0 = 0;
    y = y0 = 0;
    if (redirect == 4)
      y = y0 = 2;
    page = redirect;
    scanning = 0;
    input = "";
    strcpy(config.ssid, tssid);
    EEPROM.put(0, config);
    Serial.println(config.ssid);
    delay(2000);
    lcd.clear();
    delay(100);
    return;
  }

  if (input == "connection error" && scanning == 2) {
    lcd.clear();
    delay(100);
    lcd.setCursor(7, 1);
    lcd.print("Error!");
    lcd.setCursor(1, 3);
    lcd.print("! PSW: chessmaster");
    scanning = 0;
    input = "";
    delay(2500);
    lcd.clear();
    delay(100);
  }

  if (scanning == 2) {
    lcd.setCursor(3, 1);
    lcd.print("Connecting to");
    tssid[20] = '\0';
    lcd.setCursor((20 - strlen(tssid)) / 2, 2);
    lcd.print(tssid);
    return;
  }

  if (scanning == 0) {
    Serial1.println("wifi");
    scanning = 1;
  }

  int numItems = size + 1;
  strcpy(wifis[numItems - 1], "Exit");

  y = constrain(y, 0, numItems - 1);

  lcd.setCursor(8, 0);
  lcd.print("Wifi");

  if (connected == true) {
    lcd.setCursor(19, 0);
    lcd.write(byte(4));
  }

  static int start = 0;
  if (y < start) {
    start = y;
  } else if (y >= start + 3) {
    start = y - 2;
  }

  int end = min(start + 3, numItems);

  if (start > 0) {
    lcd.setCursor(19, 1);
    lcd.write(byte(1));
  } else {
    lcd.setCursor(19, 1);
    lcd.print(" ");
  }

  if (end < numItems) {
    lcd.setCursor(19, 3);
    lcd.write(byte(0));
  } else {
    lcd.setCursor(19, 3);
    lcd.print(" ");
  }


  for (int i = start; i < end; i++) {
    int row = i - start + 1;
    lcd.setCursor(0, row);

    if (i == y) {
      if (strcmp(config.ssid, wifis[i]) == 0 && connected == true) {
        if (ddlay(1000)) {
          status++;
          status = status % 2;
        }

        if (status == 0) {
          lcd.write(2);
          lcd.print(" ");
        } else
          lcd.print("> ");
      } else
        lcd.print("> ");
    } else if (strcmp(config.ssid, wifis[i]) == 0 && connected == true) {
      lcd.write(2);
      lcd.print(" ");
    } else
      lcd.print("  ");

    char buffer[19];
    snprintf(buffer, sizeof(buffer), "%-18.18s", wifis[i]);
    lcd.print(buffer);
  }

  if (end < 3)
    for (int i = end; i < 3; i++) {
      lcd.setCursor(0, i + 1);
      lcd.print("                  ");
    }

  if (click) {
    click = 0;
    prevent = 1;
    status = 0;
    if (y == numItems - 1) {
      page = 0;
      scanning = 0;
      x = x0 = 0;
      y = y0 = 0;
      if (redirect == 4) {
        y = y0 = 2;
        page = redirect;
      }
      if (redirect == 2)
        x = x0 = 1;
      if (redirect == 7) {
        page = 1;
        y = y0 = stockfish - 1;
        stockfish = 0;
      }
      input = "";
      lcd.clear();
    } else {
      if (strcmp(config.ssid, wifis[y]) != 0 || connected == false) {
        scanning = 2;
        strcpy(tssid, wifis[y]);
        Serial1.println(String("wifi ") + tssid + ":chessmaster");
        lcd.clear();
        delay(100);
      }
    }
  }
}

void about() {
  struct MenuItem {
    const char *label;
    int page;
  };

  const MenuItem items[] = {{"Credits", 6}, {"Exit", 0}};

  const int numItems = sizeof(items) / sizeof(items[0]);

  y = constrain(y, 0, numItems - 1);

  lcd.setCursor(7, 0);
  lcd.print("About");
  lcd.setCursor(0, 1);
  lcd.print("  ChessOS " + version);

  static int start = 0;
  if (y < start) {
    start = y;
  } else if (y >= start + 3) {
    start = y - 2;
  }

  int end = min(start + 3, numItems);

  for (int i = start; i < end; i++) {
    int row = i - start + 2;
    lcd.setCursor(0, row);

    if (i == y)
      lcd.print("> ");
    else
      lcd.print("  ");

    lcd.print(items[i].label);
  }

  if (click) {
    click = 0;
    prevent = 1;
    if (items[y].page) {
      redirect = 8;
      page = items[y].page;
      y = x = 0;
      y0 = x0 = 0;
      if (items[y].page == 6) {
        y = y0 = 1;
      }
      lcd.clear();
      delay(100);
    } else if (y == numItems - 1) {
      page = redirect = 4;
      y = y0 = 0;
      x = x0 = 0;
      lcd.clear();
      delay(100);
    }
  }
}

void settings() {
  struct MenuItem {
    const char *label;
    int page;
  };

  const MenuItem settings[] = {
    {"About", 8}, {"Elo: ", 0}, {"Wifi", -3},
    {"Debug", -4}, {"Exit", 0}
  };

  const int numItems = sizeof(settings) / sizeof(settings[0]);
  const int range[4] = {5, 10, 50, 100};

  y = constrain(y, 0, numItems - 1);

  lcd.setCursor(6, 0);
  lcd.print("Settings");

  lcd.setCursor(17, 0);
  if (r > 0 && r < 3)
    lcd.print(" ");
  else if (r == 0)
    lcd.print("  ");
  lcd.print(range[r]);

  static int start = 0;
  if (y < start) {
    start = y;
  } else if (y >= start + 3) {
    start = y - 2;
  }

  int end = min(start + 3, numItems);

  if (start > 0) {
    lcd.setCursor(19, 1);
    lcd.write(byte(1));
  } else {
    lcd.setCursor(19, 1);
    lcd.print(" ");
  }

  if (end < numItems) {
    lcd.setCursor(19, 3);
    lcd.write(byte(0));
  } else {
    lcd.setCursor(19, 3);
    lcd.print(" ");
  }

  for (int i = start; i < end; i++) {
    int row = i - start + 1;
    lcd.setCursor(0, row);

    if (i == y)
      lcd.print("> ");
    else
      lcd.print("  ");

    char buffer[18];
    snprintf(buffer, sizeof(buffer), "%-17.17s", settings[i].label);
    lcd.print(buffer);

    lcd.setCursor(strlen(settings[i].label) + 2, row);
    if (strcmp(settings[i].label, "Elo: ") == 0) {
      if (i == y && x != x0) {
        config.elo += range[r] * (x - x0);
        if (config.elo < MIN_ELO)
          config.elo = MAX_ELO;
        if (config.elo > MAX_ELO)
          config.elo = MIN_ELO;
        x = x0 = 0;
        EEPROM.put(0, config);
      }

      lcd.print("<");
      lcd.print(config.elo);
      lcd.print("> ");
    }
  }

  if (click) {
    click = 0;
    prevent = 1;
    if (settings[y].page) {
      redirect = 4;
      page = settings[y].page;
      y = x = 0;
      y0 = x0 = 0;
      lcd.clear();
      delay(100);
    } else if (y == numItems - 1) {
      page = redirect = 0;
      y = y0 = 0;
      x = x0 = 3;
      lcd.clear();
      delay(100);
    } else {
      r++;
      if (r > 3)
        r = 0;
    }
  }
}

void replays() {
  int numItems = length + 1;
  strcpy(history[numItems - 1], "Exit");

  y = constrain(y, 0, numItems - 1);

  lcd.setCursor(6, 0);
  lcd.print("Replays");

  static int start = 0;
  if (y < start) {
    start = y;
  } else if (y >= start + 3) {
    start = y - 2;
  }

  int end = min(start + 3, numItems);

  if (start > 0) {
    lcd.setCursor(19, 1);
    lcd.write(byte(1));
  } else {
    lcd.setCursor(19, 1);
    lcd.print(" ");
  }

  if (end < numItems) {
    lcd.setCursor(19, 3);
    lcd.write(byte(0));
  } else {
    lcd.setCursor(19, 3);
    lcd.print(" ");
  }

  for (int i = start; i < end; i++) {
    lcd.setCursor(0, i - start + 1);
    if (i == y)
      lcd.print("> ");
    else
      lcd.print("  ");

    char buffer[18];
    snprintf(buffer, sizeof(buffer), "%-17.17s", history[i]);
    lcd.print(buffer);
  }

  if (click) {
    click = 0;
    prevent = 1;
    if (y == numItems - 1) {
      page = 3;
      y = y0 = 5;
      x = x0 = 0;
      lcd.clear();
      delay(100);
    }
  }
}

void stats() {
  const char *stats[] = {
      "Streak: ", "Wins: ", "Losses: ", "Draws: ", "Games: ", "Replays", "Exit"};
  const int numItems = sizeof(stats) / sizeof(stats[0]);

  y = constrain(y, 0, numItems - 1);

  lcd.setCursor(7, 0);
  lcd.print("Stats");

  static int start = 0;
  if (y < start) {
    start = y;
  } else if (y >= start + 3) {
    start = y - 2;
  }

  int end = min(start + 3, numItems);

  if (start > 0) {
    lcd.setCursor(19, 1);
    lcd.write(byte(1));
  } else {
    lcd.setCursor(19, 1);
    lcd.print(" ");
  }

  if (end < numItems) {
    lcd.setCursor(19, 3);
    lcd.write(byte(0));
  } else {
    lcd.setCursor(19, 3);
    lcd.print(" ");
  }

  for (int i = start; i < end; i++) {
    lcd.setCursor(0, i - start + 1);
    if (i == y)
      lcd.print("> ");
    else
      lcd.print("  ");

    char buffer[18];
    snprintf(buffer, sizeof(buffer), "%-17.17s", stats[i]);
    lcd.print(buffer);

    lcd.setCursor(strlen(stats[i]) + 2, i - start + 1);
    if (strcmp(stats[i], "Streak: ") == 0)
      lcd.print(config.streak);
    else if (strcmp(stats[i], "Wins: ") == 0)
      lcd.print(config.wins);
    else if (strcmp(stats[i], "Losses: ") == 0)
      lcd.print(config.losses);
    else if (strcmp(stats[i], "Draws: ") == 0)
      lcd.print(config.draws);
    else if (strcmp(stats[i], "Games: ") == 0)
      lcd.print(config.games);
  }

  if (click) {
    click = 0;
    prevent = 1;
    if (y == numItems - 2) {
      page = 9;
      y = y0 = 0;
      x = x0 = 0;
      lcd.clear();
      delay(100);
    } else if (y == numItems - 1) {
      page = 0;
      y = y0 = 0;
      x = x0 = 2;
      lcd.clear();
      delay(100);
    }
  }
}

void play(int &t, char position[4], int invalid[2]) {
  if (!connected && !ble) {
    page = -3;
    redirect = stockfish > 0 ? 7 : 2;
    timer = 0;
    strcpy(code, "");
    gap = 0;
    playing = -1;
    t = 0;
    if (playing == 1) {
      page = 0;
      x = x0 = stockfish > 0 ? 0 : 1;
      lcd.clear();
      lcd.setCursor(3, 1);
      lcd.print("Disconnected!");
      delay(2500);
    }
    lcd.clear();
    delay(100);
    return;
  }

  /*
  String pos = checkEdges(M);
  if (playing == -1 && pos.length() > 0) {
    lcd.setCursor(2, 0);
    lcd.print("Place the pieces");
    lcd.setCursor(4, 1);
    lcd.print("in position!");
    lcd.setCursor(8, 3);
    lcd.print(pos);
    return;
  }*/

  if (playing == -1) {
    int level = getGameStockfishLevel();
    Serial1.println("level " + String(level));
    Serial1.println("start");
    playing = 0;
  }

  if (x != x0) {
    if (x < 0)
      x = 1;
    if (x > 1)
      x = 0;
  }

  if (playing == 0) {
    t = 0;
    invalid[0] = -1;
    invalid[1] = -1;
    playing = 1;
  }

  unsigned long seconds = ((millis() - gap) / 1000);
  unsigned int sec = seconds % 60;
  unsigned int min = (seconds / 60) % 60;
  unsigned int hour = seconds / 3600;

  char buffer[12] = "00:00";

  if (gap > 0 && hour < 1000) {
    if (hour > 0) sprintf(buffer, "%u:%02u:%02u", hour, min, sec);
    else sprintf(buffer, "%02u:%02u", min, sec);
  }

  if (playing == 1) {
    lcd.setCursor(0, 0);
    lcd.print(buffer);

    lcd.setCursor(7, 0);
    lcd.print(t == 0 ? "WHITE" : "BLACK");

    if (stockfish > 0) {
      lcd.setCursor(12, 0);
      static int elo = STOCKFISH_ELO[getGameStockfishLevel() - 1];
      lcd.setCursor(elo > 999 ? 16 : 17, 0);
      lcd.print(elo);
    } else if (ble) {
      lcd.setCursor(19, 0);
      lcd.write(byte(5));
    } else {
      lcd.setCursor(14, 0);
      lcd.print(code);
    }

    if (strlen(comment) > 0) {
      if (ddlay(1000))
        timer++;

      if (timer > 3) {
        timer = 0;
        l = 0;
        t = 1;
        strcpy(position, "");
        strcpy(comment, "");
      }

      if (strlen(comment) > 20) {
        int totalLength = strlen(comment);
        char window[21];
        while (l < totalLength && ddlay(400)) {
          lcd.setCursor(0, 3);

          for (int j = 0; j < 20; j++) {
            window[j] = comment[(l + j) % totalLength];
          }
          window[20] = '\0';

          lcd.print(window);

          l++;
          l = l % totalLength;
        }
      } else {
        int col = (20 - strlen(comment)) / 2;
        lcd.setCursor(col, 2);
        lcd.print(comment);
      }
    } else {
      lcd.setCursor(0, 2);
      lcd.print("                    ");
    }
  }

  if (playing > 1) {
    lcd.setCursor(0, 0);
    lcd.print("                    ");

    confirm = x = 1;
    lcd.setCursor(6, 1);
    if (playing == 2)
      lcd.print("YOU WIN! ");
    if (playing == 3)
      lcd.print("  DRAW   ");
    if (playing == 4)
      lcd.print("YOU LOSE!");

    lcd.setCursor(0, 2);
    lcd.print("                    ");

    lcd.setCursor(4, 3);
    lcd.print("         ");
  }

  if (playing < 2) {
    if (confirm == 0 && playing == 1) {
      lcd.setCursor(6, 3);
      lcd.print("        ");
      if ((invalid[0] == -1 && invalid[1] == -1)) {
        lcd.setCursor(8, 3);
        lcd.print(position);
      } else {
        lcd.setCursor(6, 3);
        lcd.print("Invalid!");
      }
    } else {
      lcd.setCursor(7, 2);
      lcd.print("Exit?");
      lcd.setCursor(4, 3);
      if (x == 1) {
        lcd.print("<Yes>");
        lcd.print("   No");
      } else {
        lcd.print("Yes   ");
        lcd.print("<No>");
      }
    }
  }

  if (click) {
    click = 0;
    prevent = 1;
    lcd.clear();
    delay(100);
    if (confirm == 0) {
      confirm = 1;
      x = x0 = 0;
    } else {
      confirm = 0;
      if (x == 1) {
        x = x0 = stockfish > 0 ? 0 : 1;
        if (ble)
          x = x0 = 4;
        y = y0 = 0;
        page = redirect = 0;
        gap = 0;
        timer = 0;
        strcpy(code, "");
        Serial1.println("exit");
        config.games += 1;
        EEPROM.put(0, config);
        playing = -1;
        stockfish = 0;
        t = 0;
        input = "";
      }
    }
  }
}

void online() {
  if (!connected) {
    strcpy(code, "");
    page = -3;
    gap = 0;
    redirect = 2;
    lcd.clear();
    delay(100);
    return;
  }

  if (playing == -1) {
    Serial1.println("start");
    Serial1.println("year");
    playing = -2;
  }

  if (playing == -2 && input == "joined") {
    playing = 0;
    input = "";
    lcd.clear();
    delay(100);
  }

  if (playing == -2) {
    lcd.setCursor(1, 0);
    lcd.print("Waiting for Player");
    lcd.setCursor(7, 1);
    lcd.print(code);

    if (ddlay(1000))
      timer++;

    String fullText = "www.chessmaster" + String(year) + ".lol   ";
    int totalLength = fullText.length();

    char window[21];
    while (l < totalLength && ddlay(500)) {
      lcd.setCursor(0, 3);

      for (int j = 0; j < 20; j++) {
        window[j] = fullText[(l + j) % totalLength];
      }
      window[20] = '\0';

      lcd.print(window);

      l++;
      l = l % totalLength;
    }

    if (click && timer > 1) {
      playing = -1;
      strcpy(code, "");
      click = 0;
      gap = 0;
      prevent = 1;
      timer = 0;
      x = x0 = 1;
      y = y0 = 0;
      l = 0;
      page = 0;
      input = "";
      lcd.clear();
      delay(100);
    }
  }

  if (playing == 0) {
    timer = 0;
    l = 0;
    page = 7;
    lcd.clear();
    delay(100);
  }
}

void local() {
  if (ble && timer > 3) {
    Serial1.println("level " + String(getStockfishLevel(config.elo)));
    playing = 0;
  }

  if (playing == -1) {
    Serial1.println("year");
    Serial1.println("ble");
    playing = -2;
  }

  if (playing == -2) {
    lcd.setCursor(5, 0);
    lcd.print("Connect to");
    lcd.setCursor(5, 1);
    lcd.print("Bluetooth");

    if (ddlay(1000))
      timer++;

    String fullText = "www.chessmaster" + String(year) + ".lol   ";
    int totalLength = fullText.length();

    char window[21];
    while (l < totalLength && ddlay(500)) {
      lcd.setCursor(0, 3);

      for (int j = 0; j < 20; j++) {
        window[j] = fullText[(l + j) % totalLength];
      }
      window[20] = '\0';

      lcd.print(window);

      l++;
      l = l % totalLength;
    }

    if (click && timer > 1) {
      playing = -1;
      click = 0;
      gap = 0;
      prevent = 1;
      timer = 0;
      x = x0 = 4;
      y = y0 = 0;
      l = 0;
      page = 0;
      input = "";
      lcd.clear();
      delay(100);
    }
  }

  if (playing == 0) {
    timer = 0;
    l = 0;
    page = 7;
    lcd.clear();
    delay(100);
  }
}

void mode() {
  if (y != y0) {
    status = 0;

    if (y > 5)
      y = 0;

    if (y < 0)
      y = 5;
  }

  lcd.setCursor(8, 0);
  lcd.print("Mode");

  lcd.setCursor(19, 1);
  lcd.write(byte(1));
  lcd.setCursor(19, 3);
  lcd.write(byte(0));

  switch (y) {
  case 0:
    lcd.setCursor(7, 2);
    lcd.print(" Auto ");
    break;
  case 1:
    lcd.setCursor(7, 2);
    lcd.print(" Easy ");
    break;
  case 2:
    lcd.setCursor(7, 2);
    lcd.print("Medium");
    break;
  case 3:
    lcd.setCursor(7, 2);
    lcd.print(" Hard ");
    break;
  case 4:
    lcd.setCursor(7, 2);
    lcd.print("Insane");
    break;
  case 5:
    lcd.setCursor(7, 2);
    lcd.print(" Exit ");
    break;
  }

  if (click) {
    if (y == 5) {
      stockfish = 0;
      page = 0;
    } else {
      stockfish = y + 1;
      page = 7;
    }
    click = 0;
    prevent = 1;
    x = 0;
    x0 = 0;
    y = 0;
    y0 = 0;
    confirm = 0;
    lcd.clear();
  }
}

void home() {
  if (x != x0) {
    lcd.setCursor(6, 3);
    lcd.print("       ");
    delay(50);
    status = 0;

    if (x > 4)
      x = 0;

    if (x < 0)
      x = 4;
  }

  switch (x) {
  case 0:
    lcd.setCursor(4, 1);
    lcd.print(" < Play >   ");
    break;
  case 1:
    lcd.setCursor(4, 1);
    lcd.print(" < Online > ");
    break;
  case 2:
    lcd.setCursor(4, 1);
    lcd.print(" < Stats >  ");
    break;
  case 3:
    lcd.setCursor(4, 1);
    lcd.print("< Settings >");
    break;
  case 4:
    lcd.setCursor(4, 1);
    lcd.print(" < Local >  ");
    break;
  }

  animation(x + 2);

  if (click) {
    page = x + 1;
    click = 0;
    prevent = 1;
    x = 0;
    x0 = 0;
    y = 0;
    y0 = 0;
    confirm = 0;
    lcd.clear();
    delay(100);
  }
}

int lcdloop(int M[cell][cell], int &t, char position[4], int invalid[2]) {
  if (Serial1.available()) {
    input = Serial1.readStringUntil('\n');
    input.trim();

    if (input.length() != 0) {
      Serial.println(input);

      if (input.startsWith("wifi")) {
        size = splitString(input.substring(5), wifis);
        if (scanning == 1 && ddlay(5000))
          scanning = 0;

        input = "";
      }

      if (input.startsWith("ip ")) {
        ip = input.substring(3);
        input = "";
      }

      if (input.startsWith("year ")) {
        year = input.substring(5).toInt();
        input = "";
      }


      if (input == "connected")
        connected = true;

      if (input == "disconnected")
        connected = false;

      if (input == "ble connected") {
        timer = 0;
        ble = true;
      }

      if (input == "ble disconnected") {
        ble = false;
        if (page == 7) {
          x = x0 = 4;
          timer = 0;
          gap = 0;
          playing = -1;
          t = 0;
          page = 0;
          lcd.clear();
          lcd.setCursor(3, 1);
          lcd.print("Disconnected!");
          delay(2500);
          lcd.clear();
          delay(100);
        }
      }

      if (input.startsWith("code")) {
        strncpy(code, input.substring(5).c_str(), sizeof(code) - 1);
        code[sizeof(code) - 1] = '\0';
        invalid[0] = -1;
        invalid[1] = -1;
        t = 0;
        input = "";
      }

      if (page == 7) {
        int skip = 0;

        if (input == "stockfish") {
          if (stockfish == 0)
            stockfish = 1;
          skip = 1;
        }

        if (input.startsWith("timer ")) {
          timer = input.substring(6).toInt();
          input = "";
          gap = millis();
          skip = 1;
        }

        if (input == "check") {
          lcd.setCursor(7, 2);
          lcd.print("CHECK");
          input = "";
          skip = 1;
        }

        if (input == "win") {
          config.wins += 1;
          config.streak += 1;
          int prevelo = config.elo;
          updateEloFromResult(1.0);
          playing = 2;
          if (stockfish > 1)
            length = addReplay(history, ("+" + String(abs(config.elo - prevelo)) + " - WIN - " + String(code)).c_str());
          else if (ble) {
            length = addReplay(history, "LOCAL - WIN");
          } else
            length = addReplay(history, ("ONLINE - WIN - " + String(code)).c_str());
          skip = 1;
          gap = 0;
          strcpy(position, "");
          t = 0;

          EEPROM.put(0, config);
        }

        if (input == "draw") {
          config.draws += 1;
          int prevelo = config.elo;
          updateEloFromResult(0.5);
          playing = 3;
          if (stockfish > 1)
            length = addReplay(history, ("+" + String(abs(config.elo - prevelo)) + " - DRAW - " + String(code)).c_str());
          else if (ble) {
            length = addReplay(history, "LOCAL - DRAW");
          } else
            length = addReplay(history, ("ONLINE - DRAW - " + String(code)).c_str());
          skip = 1;
          gap = 0;
          strcpy(position, "");
          t = 0;

          EEPROM.put(0, config);
        }

        if (input == "lose") {
          config.losses += 1;
          config.streak = 0;
          int prevelo = config.elo;
          updateEloFromResult(0.0);
          playing = 4;
          if (stockfish > 1)
            length = addReplay(history, ("-" + String(abs(config.elo - prevelo)) + " - LOSS - " + String(code)).c_str());
          else if (ble) {
            length = addReplay(history, "LOCAL - LOSS");
          } else
            length = addReplay(history, ("ONLINE - LOSS - " + String(code)).c_str());
          skip = 1;
          gap = 0;
          strcpy(position, "");
          t = 0;

          EEPROM.put(0, config);
        }

        if (input.startsWith("valid")) {
          strncpy(comment, input.substring(6).c_str(), sizeof(comment) - 1);
          comment[sizeof(comment) - 1] = '\0';
          if (strlen(comment) == 0) {
            t = 1;
            strcpy(position, "");
            strcpy(comment, "");
          } else
            timer = 0;
          skip = 1;
          delay(100);
        }

        if (input == "invalid" && playing == 1) {
          char lettera = position[0];
          int colonna = position[1] - '0';

          int rigaIndex = 7 - (colonna - 1);
          int colIndex = lettera - 'a';

          invalid[0] = rigaIndex;
          invalid[1] = colIndex;
          strcpy(position, "");

          t = 0;
          skip = 1;
        }

        if (skip == 0 && input != "joined" && playing == 1) {
          char piece = input[0];
          input.remove(0, 1);
          const char *promotionName = NULL;
          if (piece == 'p' && input.length() > 4) {
            switch (input.charAt(4)) {
            case 'q':
              promotionName = "QUEEN";
              break;
            case 'r':
              promotionName = "ROOK";
              break;
            case 'b':
              promotionName = "BISHOP";
              break;
            case 'n':
              promotionName = "KNIGHT";
              break;
            }
          }
          // position is a char[5] buffer passed as a pointer, so use its
          // known capacity (4 chars + terminator), not sizeof(position).
          strncpy(position, input.c_str(), 4);
          position[4] = '\0';

          t = 1;
          strcpy(comment, "");
          if (promotionName) {
            snprintf(comment, sizeof(comment), "PROMOTED: %s", promotionName);
            timer = 0;
            l = 0;
          }
          if (confirm == 0) {
            lcd.setCursor(7, 0);
            lcd.print("BLACK");

            lcd.setCursor(0, 2);
            lcd.print("                    ");
            lcd.setCursor(2, 2);
            lcd.print(comment);

            lcd.setCursor(6, 3);
            lcd.print("  ");
            lcd.print(position);
            lcd.print("  ");
          }

          char lettera = input.charAt(2);
          int colonna = input.substring(3).toInt();

          int rigaIndex = 7 - (colonna - 1);
          int colIndex = lettera - 'a';

          if (M[rigaIndex][colIndex] == 1) {
            movePiece(input.substring(2), 1);
            eat();
          }
          movePiece(input, 1);
          movePiece(input.substring(2), 0);
          if (piece == 'k') {
            if (input == "e8c8") {
              movePiece("a8", 1);
              movePiece("d8", 0);
            }
            if (input == "e8g8") {
              movePiece("h8", 1);
              movePiece("f8", 0);
            }
          }
          if (piece == 'p') {
            char lstart = input.charAt(0);
            if (lstart != lettera && M[rigaIndex][colIndex] == 0) {
              movePiece(String(lettera) + String(input.charAt(1)), 1);
              eat();
            }
          }

          strcpy(position, "");
          strcpy(comment, "");
          delay(100);

          t = 0;
          invalid[0] = -1;
          invalid[1] = -1;
        }
      }
    }
  }

  if (page == -2) {
    if (config.ssid && strlen(config.ssid) > 0 &&
        (input != "connected" && input != "connection error"))
      return;
    else {
      input = "";
      page = -1;
    }
  }

  if (ddlay(150)) {
    click = !digitalRead(switchPin);
    if (click == 0 && prevent == 1)
      prevent = 0;
    if (click == 1 && prevent == 1)
      click = 0;
  }

  if (ddlay(250)) {
    value1 = treatValue(analogRead(joyPin1));
    value2 = treatValue(analogRead(joyPin2));
    x0 = x;
    y0 = y;

    /*
    Serial.print("y: ");
    Serial.println(value1);
    Serial.print("x: ");
    Serial.println(value2);
    Serial.print("sw: ");
    Serial.println(click);
    */

    if (value2 >= 6)
      x--;

    if (value2 <= 2)
      x++;

    if (value1 >= 6)
      y++;

    if (value1 <= 2)
      y--;
  }

  if (click)
    if (page == -1) {
      page = 0;
      x = 0;
      y = 0;
      click = 0;
      prevent = 1;
      status = 0;
      input = "";
      lcd.clear();
      delay(500);
    }

  if (page == -1 && ddlay(500)) {
    if (status % 2 == 1) {
      lcd.setCursor(6, 3);
      lcd.print("         ");
    } else {
      lcd.setCursor(6, 3);
      lcd.print("<Enter>");
    }
    status++;

    if (status == 2)
      status = 0;
  }

  switch (page) {
  case -8:
    ipaddress();
    break;
  case -7:
    ditch();
    break;
  case -6:
    calibration();
    break;
  case -5:
    squares();
    break;
  case -4:
    debug();
    break;
  case -3:
    wifi();
    break;
  case 0:
    home();
    break;
  case 1:
    mode();
    break;
  case 2:
    online();
    break;
  case 3:
    stats();
    break;
  case 4:
    settings();
    break;
  case 5:
    local();
    break;
  case 6:
    credits();
    break;
  case 7:
    play(t, position, invalid);
    break;
  case 8:
    about();
    break;
  case 9:
    replays();
    break;
  }

  delay(5);
  return playing;
}

void lcdbegin() {
  lcd.begin(20, 4);
  randomSeed(analogRead(0));
  lcd.createChar(0, arrowDown);
  lcd.createChar(1, arrowUp);
  lcd.createChar(2, checkMark);
  lcd.createChar(3, crossMark);
  lcd.createChar(4, wifiIcon);
  lcd.createChar(5, bluetoothIcon);

  pinMode(switchPin, INPUT_PULLUP);
  pinMode(resetlcd, OUTPUT);
  digitalWrite(resetlcd, HIGH);

  digitalWrite(resetlcd, LOW);
  delay(200);
  digitalWrite(resetlcd, HIGH);
  delay(500);

  lcd.setCursor(4, 1);
  lcd.print("CHESS MASTER");
  lcd.setCursor(7, 3);
  lcd.print(version);

  delay(2000);

  EEPROM.get(0, config);
  EEPROM.get(addr, S);
  EEPROM.get(addr0, S0);
  if (normalizeElo())
    EEPROM.put(0, config);
  Serial.println(config.ssid);

  Serial1.println("wifi");
  Serial1.println("ip");
  Serial1.println("year");

  if (config.ssid && strlen(config.ssid) > 0) {
    Serial1.println(String("wifi ") + config.ssid + ":chessmaster");
  }
}

void animation(int type) {
  int row = 3;
  int col = 6;

  switch (type) {
  case 0:
    lcd.setCursor(col, row);
    lcd.print(" [0_0] ");
    delay(1000);
    break;
  case 1:
    lcd.setCursor(col, row);
    lcd.print(" [^_^]/");
    delay(1000);

    lcd.setCursor(col, row);
    lcd.print(" [^_^]-");
    delay(1000);
    break;
  case 2:
    if (!ddlay(500))
      break;

    if (status > 2)
      status = 1;

    switch (status) {
    case 0:
      lcd.setCursor(col, row);
      lcd.print(" [0_0]");
      delay(200);
      break;
    case 1:
      lcd.setCursor(col, row);
      lcd.print("\\[^_^] ");
      break;
    case 2:
      lcd.setCursor(col, row);
      lcd.print(" [^_^]\\");
      break;
    }
    status++;
    break;

  case 3:
    if (!ddlay(500))
      break;

    if (status > 2)
      status = 1;

    switch (status) {
    case 0:
      lcd.setCursor(col, row);
      lcd.print(" (O-O)");
      delay(200);
      break;
    case 1:
      lcd.setCursor(col, row);
      lcd.print("\\(^-^) ");
      break;
    case 2:
      lcd.setCursor(col, row);
      lcd.print(" (^-^)\\");
      break;
    }
    status++;
    break;

  case 5:
    if (!ddlay(500))
      break;

    if (status > 1)
      status = 0;

    switch (status) {
    case 0:
      lcd.setCursor(col, row);
      lcd.print("  ***  ");
      break;
    case 1:
      lcd.setCursor(col, row);
      lcd.print("  +-+  ");
      break;
    }
    status++;
    break;

  case 6:
    if (!ddlay(500))
      break;

    if (status > 2)
      status = 1;

    switch (status) {
    case 0:
      lcd.setCursor(col, row);
      lcd.print(" (0_0)");
      delay(200);
      break;
    case 1:
      lcd.setCursor(col, row);
      lcd.print("\\(^_^) ");
      break;
    case 2:
      lcd.setCursor(col, row);
      lcd.print(" (^_^)\\");
      break;
    }
    status++;
    break;

  case 4:
    if (!ddlay(200))
      break;

    lcd.setCursor(7, row);
    unsigned long num = random(10000, 99999);
    lcd.print(num);
    break;
  }
}