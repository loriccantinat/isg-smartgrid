#ifndef MPPT_STATE_H_
#define MPPT_STATE_H_

//on définit notre structure de données
typedef struct {
  int vpv_mv;       //tension du panneau solaire (mV)
  int ipv_ma;       //courant du panneau solaire (mA)
  int vbat_mv;      //tension de la batterie (mV)
  int ibat_ma;      //courant de la batterie (mA)
  int temp_deci_c;  //température en dixièmes de °C (ex: 254 = 25.4 °C)
  int load_state;   //état sortie charge : 1 = ON, 0 = OFF
  char mode[16];    //mode régulateur : "MPPT", "FLOAT", "IDLE", "FAULT" (voir DOC)
  int fault_code;   //0 = OK, 1 = surtension, 2 = sous-tension, 3 = surchauffe
} mppt_state_t;

extern mppt_state_t g_mppt; //variable globale de mppt_state_t

#endif
