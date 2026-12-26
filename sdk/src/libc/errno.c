/* errno.c - errno and GEMDOS error mapping. */
#include <errno.h>

int errno;

int _gemdos_to_errno(long err)
{
    if (err >= 0)
        return 0;
    switch (err) {
    case EINVFN:  return ENOSYS;
    case EFILNF:  return ENOENT;
    case EPTHNF:  return ENOENT;
    case ENHNDL:  return EMFILE;
    case EACCDN:  return EACCES;
    case EIHNDL:  return EBADF;
    case ENSMEM:  return ENOMEM;
    case EIMBA:   return EFAULT;
    case EDRIVE:  return ENODEV;
    case ENSAME:  return EXDEV;
    case ENMFIL:  return ENOENT;
    case ELOCKED: return EACCES;
    case ENSLOCK: return EINVAL;
    case ERANGE_GEMDOS: return ERANGE;
    case EINTRN:  return EIO;
    case EPLFMT:  return ENOEXEC;
    case EGSBF:   return ENOMEM;
    case EBREAK:  return EINTR;
    case EXCPT:   return EINTR;
    case EDRVNR:  return ENODEV;
    case EUNCMD:  return EINVAL;
    case E_CRC:   return EIO;
    case EBADRQ:  return EINVAL;
    case E_SEEK:  return EIO;
    case EMEDIA:  return EIO;
    case ESECNF:  return EIO;
    case EPAPER:  return EIO;
    case EWRITF:  return EIO;
    case EREADF:  return EIO;
    case EWRPRO:  return EROFS;
    case E_CHNG:  return EIO;
    case EUNDEV:  return ENODEV;
    case EBADSF:  return EINVAL;
    case EOTHER:  return EIO;
    default:      return EIO;
    }
}
