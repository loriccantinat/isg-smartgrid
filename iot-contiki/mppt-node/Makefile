# Nom du projet
CONTIKI_PROJECT = mppt-node
all: $(CONTIKI_PROJECT)

# Chemin absolu vers le répertoire Contiki-NG
CONTIKI = $(HOME)/projets/contiki-ng

# Dossier et fichiers sources des ressources CoAP
PROJECTDIRS += resources
PROJECT_SOURCEFILES += res-telemetry.c res-status.c res-load.c

# Active le support du protocole CoAP
MODULES += os/net/app-layer/coap

include $(CONTIKI)/Makefile.include