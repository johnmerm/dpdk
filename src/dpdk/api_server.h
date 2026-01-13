#ifndef API_SERVER_H
#define API_SERVER_H

#include "packet_processor.h"

/* Start API server */
int api_server_start(struct processor_context *ctx, uint16_t port);

/* Stop API server */
void api_server_stop(void);

#endif /* API_SERVER_H */
