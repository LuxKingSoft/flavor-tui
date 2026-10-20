#ifndef FLAVOR_ERROR_H
#define FLAVOR_ERROR_H

typedef enum {
	FLV_OK = 0,           /* Éxito                                   */
	FLV_END,              /* Fin de stream (no es error)             */
	FLV_INVALID_ARG,      /* Puntero NULL, argumento inválido        */
	FLV_NO_MEMORY,        /* Fallo de malloc/realloc                 */
	FLV_PERMISSION,       /* Acceso denegado                         */
	FLV_NOT_FOUND,        /* Archivo o directorio no encontrado      */
	FLV_NOT_DIR,          /* No es un directorio                     */
	FLV_NAME_TOO_LONG,    /* Nombre demasiado largo                  */
	FLV_TOO_MANY_OPEN,    /* Demasiados archivos abiertos            */
	FLV_LOOP,             /* Demasiados enlaces simbólicos           */
	FLV_IO,               /* Error de Entrada/Salida                 */
	FLV_THREAD,           /* Error de hilo                           */
	FLV_CANCELLED,        /* Operación cancelada                     */
	FLV_BUSY,             /* Recurso ocupado                         */
	FLV_WOULD_BLOCK,      /* Bloqueo (non-blocking)                  */
	FLV_UNKNOWN           /* Error desconocido                       */
} flavor_error;

const char *flavor_strerror(flavor_error code);

#endif /* FLAVOR_ERROR_H */
