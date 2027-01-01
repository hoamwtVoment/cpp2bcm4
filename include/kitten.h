#pragma once
void kitten_say(int);
void say(const char *);
void setXY(double,double);
void setX(double);
void setY(double);
void changeX(double);
void changeY(double);
void move(double);
void turn(double);
void setSize(double);
void waitSeconds(double);
void show(void);
void hide(void);
void penDown(void);
void penUp(void);
void penSize(double);
void clearPen(void);
int randomInt(int,int);
int keyPressed(int);
int mouseDown(void);
double mouseX(void);
double mouseY(void);
#define KEY_A 65
#define KEY_D 68
#define KEY_W 87
#define KEY_S 83
#define KEY_SPACE 32
#define KEY_LEFT 37
#define KEY_UP 38
#define KEY_RIGHT 39
#define KEY_DOWN 40
