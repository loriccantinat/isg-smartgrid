#!/usr/bin/env python3
"""Collecteur CoAP (aiocoap)"""

import asyncio # pour faire de l'asynchrone en python
import csv
import json
import logging
from datetime import datetime, timezone
from pathlib import Path
from typing import Any

from aiocoap import Code, Context, Message #lib pour le coap en python

import argparse #permet de gérer les arguments passés au script (soit PUT soit GET)
from aiocoap.error import Error as CoapError #gestion des erreurs CoAP

COAP_CONTENT_FORMAT_JSON = 50

#ca va servir pour la construction du CSV
CSV_HEADERS = [
    "timestamp_utc",
    "vpv_v",
    "ipv_a",
    "ppv_w",
    "vbat_v",
    "ibat_a",
    "pbat_w",
    "temp_c",
    "load",
    "mode",
    "fault",
]

#on met en place un logger à différents niveaux 
logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s [%(levelname)s] %(message)s",
    datefmt="%H:%M:%S",
)
logger = logging.getLogger("mppt-collector")

#fonction asynchrone pour faire un GET CoAP et récupérer du JSON
async def coap_get_json(
        context: Context, host: str, path: str, timeout: float = 5.0
) -> dict[str, Any]:
    uri = f"coap://[{host}]{path}" #les "[]" sont nécessaires pour les adresses IPv6
    request = Message(code=Code.GET, uri=uri)

    #on récupère la réponse en faisant un await
    response = await asyncio.wait_for(context.request(request).response, timeout=timeout)
    if not response.code.is_successful():
        raise RuntimeError(f"Erreur CoAP sur {path} : {response.code}")

    #on renvoie en JSON
    return json.loads(response.payload.decode("utf-8"))

#fonction asynchrone pour faire un PUT CoAP et envoyer du JSON
async def coap_set_load(
        context: Context, host: str, state: int, timeout: float = 5.0
) -> dict[str, Any]:    
    uri = f"coap://[{host}]/mppt/load" #les "[]" sont nécessaires pour les adresses IPv6
    payload = json.dumps({"state": state}).encode("utf-8")
    request = Message(code=Code.PUT, uri=uri, payload=payload)
    request.opt.content_format = COAP_CONTENT_FORMAT_JSON

    #on récupère la réponse en faisant un await
    response = await asyncio.wait_for(context.request(request).response, timeout=timeout)
    if not response.code.is_successful():
        raise RuntimeError(f"Échec PUT /mppt/load : {response.code}")

    return json.loads(response.payload.decode("utf-8"))

#fonction qui convertit les valeurs brutes en valeurs normalisées
def normalize_reading(
        telemetry: dict[str, Any], status: dict[str, Any]
) -> dict[str, Any]:
    vpv_v = telemetry["vpv"] / 1000.0 #mV -> V
    ipv_a = telemetry["ipv"] / 1000.0 #mA -> A
    vbat_v = telemetry["vbat"] / 1000.0 #mV -> V
    ibat_a = telemetry["ibat"] / 1000.0 #mA -> A
    temp_c = telemetry["t"] / 10.0 #centièmes de °C -> °C

    return {
        # on date le timestamp en UTC ici (car le noeud n'a pas d'horloge temps réel)
        "timestamp_utc": datetime.now(timezone.utc).isoformat(timespec="seconds"),
        "vpv_v": round(vpv_v, 3),
        "ipv_a": round(ipv_a, 3),
        "ppv_w": round(vpv_v * ipv_a, 2),
        "vbat_v": round(vbat_v, 3),
        "ibat_a": round(ibat_a, 3),
        "pbat_w": round(vbat_v * ibat_a, 2),
        "temp_c": round(temp_c, 1),
        "load": int(telemetry["load"]),
        "mode": str(status["mode"]),
        "fault": int(status["fault"]),
    }

#fonction qui écrit les données normalisées dans un fichier CSV
def append_to_csv(
        csv_path: Path, row: dict[str, Any]
) -> None:
    file_exists = csv_path.exists() and csv_path.stat().st_size > 0
    csv_path.parent.mkdir(parents=True, exist_ok=True)

    with csv_path.open("a", newline="", encoding="utf-8") as csvfile:
        #on utilise DictWriter pour écrire les données dans la bonne colonne (se base sur le nom de clé, très pratique)
        writer = csv.DictWriter(csvfile, fieldnames=CSV_HEADERS) 
        if not file_exists:
            writer.writeheader()
        writer.writerow(row)


# #test GET et PUT CoAP
# async def test_rapide() -> None:
#     context = await Context.create_client_context()
#     #try/finally pour s'assurer que le socket UDP est fermé même en cas d'erreur
#     try:
#         telemetry = await coap_get_json(context, "fd00::202:2:2:2", "/mppt/telemetry")
#         status = await coap_get_json(context, "fd00::202:2:2:2", "/mppt/status")
        
#         record = normalize_reading(telemetry, status)
#         logger.info("Mesure normalisée : %s", record)

#         csv_file = Path("test_measurements.csv")
#         append_to_csv(csv_file, record)
#         logger.info("Ligne ajoutée dans %s", csv_file)
#     finally:
#         await context.shutdown()


# => Pour les deux fonctions qui suivent on catch les erreurs avec un try/except

#boucle de polling qui récupère les données tout les x secondes et les écrit dans un CSV
async def poll_loop(
        host: str, interval: float, timeout: float, csv_path: Path | None
) -> None:
    context = await Context.create_client_context() #on crée le contexte CoAP (socket UDP)
    logger.info("Démarrage de la collecte sur [%s] (intervalle=%ss)", host, interval)

    try:
        while True:
            try:
                telemetry = await coap_get_json(context, host, "/mppt/telemetry", timeout)
                status = await coap_get_json(context, host, "/mppt/status", timeout)
                record = normalize_reading(telemetry, status)

                #on loggue les données normalisées dans le terminal (stdout)
                log_msg = (
                    f"PV={record['vpv_v']:.2f}V/{record['ipv_a']:.3f}A ({record['ppv_w']:.2f}W) | "
                    f"BAT={record['vbat_v']:.2f}V/{record['ibat_a']:.3f}A ({record['pbat_w']:.2f}W) | "
                    f"T={record['temp_c']:.1f}°C | Load={record['load']} | "
                    f"Mode={record['mode']} (fault={record['fault']})"
                )

                if record["fault"] != 0 or record["mode"] == "FAULT":
                    logger.warning("ALERTE BMS -> %s", log_msg)
                else:
                    logger.info("%s", log_msg)

                if csv_path is not None:
                    append_to_csv(csv_path, record)

            except asyncio.TimeoutError:
                logger.error("Timeout CoAP (>%ss) : nœud [%s] injoignable.", timeout, host)
            except (CoapError, json.JSONDecodeError, KeyError, RuntimeError) as exc:
                logger.error("Erreur lors du relevé : %s", exc)

            await asyncio.sleep(interval)
    finally:
        await context.shutdown()
        logger.info("Contexte CoAP fermé proprement.")

#permet juste d'envoyer un PUT pour changer l'état de la charge (0=OFF, 1=ON)
async def run_set_load(
        host: str, state: int, timeout: float
) -> None:
    context = await Context.create_client_context()
    try:
        response = await coap_set_load(context, host, state, timeout)
        logger.info("Commande PUT /mppt/load réussie : %s", response)
    except asyncio.TimeoutError:
        logger.error("Timeout CoAP (>%ss) lors de la commande PUT.", timeout)
    except (CoapError, json.JSONDecodeError, RuntimeError) as exc:
        logger.error("Erreur lors de la commande PUT : %s", exc)
    finally:
        await context.shutdown()

#parseur des arguments d'entrés pour le script (polling ou PUT) et info sur les commandes
def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Collecteur CoAP pour nœud MPPT/BMS")
    parser.add_argument("--host", default="fd00::202:2:2:2", help="Adresse IPv6 du nœud CoAP")
    parser.add_argument("--interval", type=float, default=5.0, help="Période de polling en secondes")
    parser.add_argument("--timeout", type=float, default=5.0, help="Timeout CoAP par requête (s)")
    parser.add_argument("--csv", type=Path, default=None, help="Chemin du fichier CSV de sortie")
    parser.add_argument("--set-load", type=int, choices=[0, 1], default=None, help="Envoie une commande PUT /mppt/load (0 ou 1) puis quitte",)
    return parser.parse_args()


def main() -> None:
    args = parse_args() #on commence par passer les arguments du script
    try:
        if args.set_load is not None: #si on --set-load on fait un PUT
            asyncio.run(run_set_load(args.host, args.set_load, args.timeout))
        else: #sinon on fait un polling
            asyncio.run(poll_loop(args.host, args.interval, args.timeout, args.csv))
    except KeyboardInterrupt:
        logger.info("Arrêt demandé par l'utilisateur.")


if __name__ == "__main__":
    main()