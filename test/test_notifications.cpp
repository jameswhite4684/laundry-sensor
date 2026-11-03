#include <cstdio>
#include <cstring>
const char* NAME="Basement dryer";
int over=0;
int checked=0;
void show(const char* ctx,const char* title,const char* body){
  int tl=(int)strlen(title), bl=(int)strlen(body);
  printf("  %-18s  %-30s | %s\n",ctx,title,body);
  printf("  %-18s  title %d ch, body %d ch%s\n\n","",tl,bl,
    bl>140?"   <-- TOO LONG, phone will truncate":"");
  ++checked;
  if(bl>140)++over;
}
int main(){
  char t[64],b[200];
  printf("\n");
  snprintf(t,sizeof(t),"%s is done",NAME);
  snprintf(b,sizeof(b),"%s finished after %u minutes.",NAME,34u);
  show("cycle finished",t,b);

  snprintf(t,sizeof(t),"Still in the %s",NAME);
  snprintf(b,sizeof(b),"Laundry has been sitting in the %s for %u minutes.",NAME,15u);
  show("reminder 1",t,b);
  snprintf(b,sizeof(b),"Laundry has been sitting in the %s for %u minutes.",NAME,60u);
  show("reminder 4",t,b);

  snprintf(t,sizeof(t),"%s needs attention",NAME);
  snprintf(b,sizeof(b),"%s (%s vs normal). %s","Taking longer to dry","+31%","Check the lint trap and vent duct.");
  show("health: vent",t,b);
  snprintf(b,sizeof(b),"%s (%s vs normal). %s","Knocking or impact noise developing","+20%","Listen for knocking; worth a service check.");
  show("health: roller",t,b);
  snprintf(b,sizeof(b),"%s (%s vs normal). %s","Vibrating harder than usual","+38%","Check the levelling feet first.");
  show("health: vibration",t,b);

  show("setup test","Laundry Sensor","Test notification. Setup is working.");

  printf("  OLD long-form body, for comparison:\n");
  snprintf(b,sizeof(b),"%s (%s vs normal). %s","Taking longer to dry","+31%",
    "Restricted airflow (lint trap, vent duct or exterior flap) is the usual cause. A weakening heating element or thermostat is the next thing to check.");
  printf("  %d ch -- %s\n\n",(int)strlen(b),b);

  printf("  %d notifications checked, %d over the 140-char guide\n",checked,over);
  printf("  %s\n\n",over?"PROBLEM":"ALL WITHIN LIMITS");
  return over?1:0;
}
