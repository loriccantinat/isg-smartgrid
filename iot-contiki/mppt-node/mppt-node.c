#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "contiki.h"
#include "coap-engine.h"
#include "dev/serial-line.h"
#include "mppt-state.h"

//on utilise les ressources définies dans /resources
extern coap_resource_t res_mppt_telemetry;
extern coap_resource_t res_mppt_status;
extern coap_resource_t res_mppt_load;

//allocation mémoire avec des valeurs par défaut
//car on avait explicité le extern dans mppt-state.h, donc on doit définir la variable globale ici
mppt_state_t g_mppt = {
    .vpv_mv = 18100, //correspond à 18.1V
    .ipv_ma = 420, //correspond à 0.42A
    .vbat_mv = 3750, //correspond à 3.75V
    .ibat_ma = 350, //correspond à 0.35A
    .temp_deci_c = 245, //correspond à 24.5°C
    .load_state = 1, //correspond à ON
    .mode = "MPPT", //correspond au mode MPPT
    .fault_code = 0 //correspond à OK
};

//on déclare le processus principal du noeud
PROCESS(mppt_node_process, "MPPT CoAP Senser Node");
AUTOSTART_PROCESSES(&mppt_node_process); //lancement automatique au démarrage du noeud

//on va utiliser une fonction simulant un processus de charge
//on l'interromp dès qu'une trame est reçue sur le port série (UART) => plus besoin de simuler le process
static void update_simulated_values(uint32_t tick) {

    //on simule une variation des valeurs de tension et de courant du panneau solaire
    g_mppt.vpv_mv = 18000 + (int)((tick % 5) * 120); //variation de 0 à 480 mV
    g_mppt.ipv_ma = 400 + (int)((tick % 4) * 35); //variation de 0 à 105 mA

    //on fait la batterie jusqu'à 4.2V, puis on se met en mode FLOAT (charge terminée)
    if (g_mppt.vbat_mv < 4200) {
        g_mppt.vbat_mv += 15; //on ajoute 15 mV à chaque tick
        snprintf(g_mppt.mode, sizeof(g_mppt.mode), "MPPT"); //on est en mode MPPT tant que la batterie n'est pas pleine
        g_mppt.ibat_ma = g_mppt.load_state ? 320 : 450; //on simule un courant de charge plus faible si la charge est activée
    } else {
        g_mppt.vbat_mv = 4200; //on plafonne la tension de la batterie à 4.2V
        snprintf(g_mppt.mode, sizeof(g_mppt.mode), "FLOAT"); //on passe en mode FLOAT quand la batterie est pleine
        g_mppt.ibat_ma = 40; //on met pas à 0 le courant de charge pour simuler une petite consommation de la batterie quand même
    }
}

//décodage trame UART
//format : vpv,ipv,vbat,ibat,temp,load,mode,fault attendu par le STM32
static int parse_serial_frame(const char *line) {
    int vpv, ipv, vbat, ibat, temp, load, fault;
    char mode_buf[16];

    int parsed = sscanf(line, "%d,%d,%d,%d,%d,%d,%15[^,],%d",
                      &vpv, &ipv, &vbat, &ibat, &temp, &load, mode_buf, &fault);

    //on vérifie que tous les champs ont été correctement parsés avant de maj
    if (parsed == 8) {
        g_mppt.vpv_mv = vpv;
        g_mppt.ipv_ma = ipv;
        g_mppt.vbat_mv = vbat;
        g_mppt.ibat_ma = ibat;
        g_mppt.temp_deci_c = temp;
        g_mppt.load_state = (load != 0) ? 1 : 0;
        snprintf(g_mppt.mode, sizeof(g_mppt.mode), "%s", mode_buf);
        g_mppt.fault_code = fault;
        return 1; //succès du parsing
    }

    return 0; //échec du parsing
}

//on lance le processus principal du noeud CoAP
PROCESS_THREAD(mppt_node_process, ev, data) {
    static struct etimer sim_timer; //timer pour la simu
    static uint32_t tick_count = 0; //compteur de ticks pour la simu
    static int simulation_active = 1; //flag pour savoir si la simulation est active

    PROCESS_BEGIN(); //initialisation du processus

    //ATTENTION : pas de '/' car il est déjà ajouté par le moteur CoAP
    coap_activate_resource(&res_mppt_telemetry, "mppt/telemetry");
    coap_activate_resource(&res_mppt_status, "mppt/status");
    coap_activate_resource(&res_mppt_load, "mppt/load");

    //on lance le timer 
    etimer_set(&sim_timer, 5*CLOCK_SECOND); //maj tt les 5s

    while(1) {
        PROCESS_WAIT_EVENT();

        if (ev == PROCESS_EVENT_TIMER && data == &sim_timer) {
            if (simulation_active) {
                tick_count++;
                update_simulated_values(tick_count);
                printf("[SIM] Vpv=%dmV Vbat=%dmV Mode=%s Load=%d\n",
                    g_mppt.vpv_mv, g_mppt.vbat_mv, g_mppt.mode, g_mppt.load_state);
            }
            etimer_reset(&sim_timer); //on relance le timer pour la prochaine itération
        } else if (ev == serial_line_event_message) {
            if (parse_serial_frame((const char *)data)) {
                simulation_active = 0; //on arrête la simulation dès qu'on reçoit une trame valide
                printf("[UART->COAP] Trame recue : Vbat=%dmV Mode=%s Fault=%d\n",
               g_mppt.vbat_mv, g_mppt.mode, g_mppt.fault_code);
            } else {
                printf("[UART] Format ignore : %s\n", (const char *)data);
            }
        }
    }
    PROCESS_END(); //fin du processus
}