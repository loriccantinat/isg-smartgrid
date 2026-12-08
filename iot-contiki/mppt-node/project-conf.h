#ifndef PROJECT_CONF_H_
#define PROJECT_CONF_H_

/***
Si on veut éviter que les JSON soient découpés en plusieurs 
morceaux, on peut augmenter la taille maximale des chunks. 
-> utile pour envoyer des JSON volumineux dans les réponses.
*/
#define REST_MAX_CHUNK_SIZE 128

#endif 