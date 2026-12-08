#include <stdio.h>
#include <string.h>
#include "coap-engine.h"
#include "mppt-state.h"

//fonction pour gérer les requêtes GET
static void res_get_handler(coap_message_t *request, coap_message_t *response, uint8_t *buffer, uint16_t preferred_size, int32_t *offset) {
    int len = snprintf((char *)buffer, preferred_size,
                     "{\"state\":%d}",
                     g_mppt.load_state);
    if (len < 0) { 
        len = 0;
    } else if (len >= preferred_size) { 
        len = preferred_size - 1;
    }

    //on configure la réponse CoAP avec le type de contenu et le payload
    coap_set_header_content_format(response, APPLICATION_JSON);
    coap_set_payload(response, buffer, (size_t)len);
}

//fonction pour gérer les requêtes PUT
static void res_put_handler(coap_message_t *request, coap_message_t *response, uint8_t *buffer, uint16_t preferred_size, int32_t *offset) {
    const uint8_t *chunk = NULL;
    char payload_str[64];
    int len = coap_get_payload(request, &chunk); //on récupère le payload de la requête CoAP

    //on vérifie que le payload est valide (non nul et de taille correcte)
    if (len <= 0 || chunk == NULL || len >= (int)sizeof(payload_str)) {
        coap_set_status_code(response, BAD_REQUEST_4_00);
        return;
    }

    //on copie le payload dans une chaîne de caractères pour pouvoir le manipuler ensuite
    memcpy(payload_str, chunk, (size_t)len);
    payload_str[len] = '\0';

    //on vérifie si le payload contient "state":1 ou "state":0 pour mettre à jour l'état de la charge
    if (strstr(payload_str, "\"state\":1") != NULL ||
        strstr(payload_str, "\"state\": 1") != NULL) {
        g_mppt.load_state = 1;
        printf("[UART->STM32] LOAD:1\n");
    } else if (strstr(payload_str, "\"state\":0") != NULL ||
                strstr(payload_str, "\"state\": 0") != NULL) {
        g_mppt.load_state = 0;
        printf("[UART->STM32] LOAD:0\n");
    //si le payload ne contient pas de valeur valide pour "state", on renvoie une erreur
    } else {
        coap_set_status_code(response, BAD_REQUEST_4_00);
        return;
    }

    //on configure la réponse CoAP avec le code de statut et le payload
    coap_set_status_code(response, CHANGED_2_04);
    int resp_len = snprintf((char *)buffer, preferred_size,
                          "{\"state\":%d}", g_mppt.load_state);
    //on vérifie que la taille de la réponse est correcte avant de l'envoyer
    if (resp_len > 0 && resp_len < preferred_size) {
        coap_set_header_content_format(response, APPLICATION_JSON);
        coap_set_payload(response, buffer, (size_t)resp_len);
    }
}

RESSOURCE(res_mppt_load, //le nom de la ressource
    "title=\"MPPT Load Control\";rt=\"json\"", //les métadonnées (renvoyées à ./well-known/core)
    res_get_handler, //la fonction quand on recoit un GET
    NULL, //on ne gère pas les POST
    res_put_handler, //la fonction quand on recoit un PUT
    NULL //on ne gère pas les DELETE
    );
    