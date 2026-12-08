CONTIKI_PROJECT = mppt-node #nom du projet
all: $(CONTIKI_PROJECT) 

CONTIKI = $(HOME)/projets/contiki-ng #chemin absolu vers le répertoire contiki-ng

#notre dossier contenant les fichiers sources des ressources CoAP
PROJECTDIRS += resources
#nos fichiers sources des ressources CoAP
PROJECT_SOURCEFILES += res-telemetry.c res-status.c res-load.c 

#active le support du protocole CoAP
MODULES += os/net/app-layer/coap

include $(CONTIKI)/Makefile.include