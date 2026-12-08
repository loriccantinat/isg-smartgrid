#include <stdio.h>
#include <string.h>
#include "coap-engine.h"
#include "mppt-state.h"


static void res_get_handler(coap_message_t *request, coap_message_t *response, uint8_t *buffer, uint16_t preferred_size, int32_t *offset) {
    //construction de la réponse JSON (len compte le nombre d'octets écrits dans le buffer)
    int len = snsprint((char *)buffer, preferred_size, 
                    "{\"vpv\":%d,\"ipv\":%d,\"vbat\":%d,\"ibat\":%d,\"t\":%d,\"load\":%d}",
                     g_mppt.vpv_mv,
                     g_mppt.ipv_ma,
                     g_mppt.vbat_mv,
                     g_mppt.ibat_ma,
                     g_mppt.temp_deci_c,
                     g_mppt.load_state);
    if (len < 0) { //si len est négatif, c'est qu'il y a eu une erreur d'écriture dans le buffer
        len = 0; /**
            plus bas, on convertit len en (size_t)len,
            si len est négatif, on aura une conversion en un grand nombre positif, ce qui fera planter le noeud
            donc on le met à 0 pour éviter ce problème.
        */
    //on plafonne la taille de len à preferred_size - 1 pour éviter de dépasser la taille du buffer
    } else if (len >= preferred_size) { 
        len = preferred_size - 1;
    }

    //on configure la réponse CoAP avec le type de contenu et le payload
    coap_set_header_content_format(response, APPLICATION_JSON);
    coap_set_payload(response, buffer, (size_t)len);
}

RESSOURCE(res_mppt_telemetry, //le nom de la ressource
    "title=\"MPPT Telemetry\";rt=\"json\"", //les métadonnées (renvoyées à ./well-known/core)
    res_get_handler, //la fonction quand on recoit un GET
    NULL, //on ne gère pas les POST
    NULL, //on ne gère pas les PUT
    NULL //on ne gère pas les DELETE
);