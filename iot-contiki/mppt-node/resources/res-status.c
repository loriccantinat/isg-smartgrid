#include <stdio.h>
#include <string.h>
#include "coap-engine.h"
#include "mppt-state.h"

//fonction pour gérer les requêtes GET
static void res_get_handler(coap_message_t *request, coap_message_t *response, uint8_t *buffer, uint16_t preferred_size, int32_t *offset) {
    int len = snprintf((char *)buffer, preferred_size,
                     "{\"mode\":\"%s\",\"fault\":%d}",
                     g_mppt.mode,
                     g_mppt.fault_code);
    if (len < 0) { 
        len = 0;
    } else if (len >= preferred_size) { 
        len = preferred_size - 1;
    }

    //on configure la réponse CoAP avec le type de contenu et le payload
    coap_set_header_content_format(response, APPLICATION_JSON);
    coap_set_payload(response, buffer, (size_t)len);
}

RESSOURCE(res_mppt_status, //le nom de la ressource
    "title=\"MPPT Status\";rt=\"json\"", //les métadonnées (renvoyées à ./well-known/core)
    res_get_handler, //la fonction quand on recoit un GET
    NULL, //on ne gère pas les POST
    NULL, //on ne gère pas les PUT
    NULL //on ne gère pas les DELETE
    );