#ifndef STORAGE_H
#define STORAGE_H

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t storage_init(void);
const char *storage_get_log_path(void);

#ifdef __cplusplus
}
#endif

#endif /* STORAGE_H */
