#ifndef MOSQUITTO_H
#define MOSQUITTO_H

#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Return codes */
#define MOSQ_ERR_SUCCESS           0

/* Structures */
struct mosquitto;
typedef struct mosquitto mosquitto;

struct mosquitto_message {
    int mid;
    char *topic;
    void *payload;
    int payloadlen;
    int qos;
    bool retain;
};
typedef struct mosquitto_message mosquitto_message;

/* Callback functions */
typedef void (*mosquitto_callback)(struct mosquitto *mosq, void *userdata, const struct mosquitto_message *message);

/* Library functions */
int mosquitto_lib_init(void);
int mosquitto_lib_cleanup(void);

struct mosquitto *mosquitto_new(const char *id, bool clean_session, void *userdata);
void mosquitto_destroy(struct mosquitto *mosq);

int mosquitto_connect(struct mosquitto *mosq, const char *host, int port, int keepalive);
int mosquitto_disconnect(struct mosquitto *mosq);

int mosquitto_publish(struct mosquitto *mosq, int *mid, const char *topic,
                   int payloadlen, const void *payload, int qos, bool retain);
int mosquitto_subscribe(struct mosquitto *mosq, int *mid, const char *sub, int qos);
int mosquitto_unsubscribe(struct mosquitto *mosq, int *mid, const char *sub);

int mosquitto_loop_start(struct mosquitto *mosq);
int mosquitto_loop_stop(struct mosquitto *mosq, bool force);
int mosquitto_loop(struct mosquitto *mosq, int timeout, int max_packets);

void mosquitto_message_callback_set(struct mosquitto *mosq, mosquitto_callback cb);
void mosquitto_connect_callback_set(struct mosquitto *mosq, void (*cb)(struct mosquitto *mosq, void *userdata, int result));
void mosquitto_disconnect_callback_set(struct mosquitto *mosq, void (*cb)(struct mosquitto *mosq, void *userdata, int result));

const char *mosquitto_strerror(int mosq_errno);

#ifdef __cplusplus
}
#endif

#endif /* MOSQUITTO_H */
