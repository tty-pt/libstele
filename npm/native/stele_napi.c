#include <node_api.h>
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <ttypt/stele.h>

static napi_value SteleNowMs(napi_env env, napi_callback_info info) {
    (void)info;
    uint64_t now = stl_now_ms();
    napi_value res;
    napi_create_bigint_uint64(env, now, &res);
    return res;
}

static napi_value SteleSelfRssBytes(napi_env env, napi_callback_info info) {
    (void)info;
    uint64_t rss = stl_self_rss_bytes();
    napi_value res;
    napi_create_int64(env, (int64_t)rss, &res);
    return res;
}

static void SteleFileLockFinalizer(napi_env env, void *data, void *hint) {
    (void)env;
    (void)hint;
    stl_file_lock_t *lk = (stl_file_lock_t *)data;
    if (lk) {
        stl_file_lock_release(lk);
        free(lk);
    }
}

static const char *errno_code_str(int err) {
    switch (err) {
        case EACCES: return "EACCES";
        case EPERM: return "EPERM";
        case ENOENT: return "ENOENT";
        case ENOTDIR: return "ENOTDIR";
        case EISDIR: return "EISDIR";
        case EROFS: return "EROFS";
        case EINVAL: return "EINVAL";
        case EMFILE: return "EMFILE";
        case ENFILE: return "ENFILE";
        default: return "EIO";
    }
}

static bool get_utf8_arg(napi_env env, napi_callback_info info, char *buf, size_t cap) {
    size_t argc = 1;
    napi_value args[1];
    if (napi_get_cb_info(env, info, &argc, args, NULL, NULL) != napi_ok || argc < 1) {
        napi_throw_type_error(env, "ERR_INVALID_ARG_TYPE", "Expected path string argument");
        return false;
    }
    napi_valuetype t;
    if (napi_typeof(env, args[0], &t) != napi_ok || t != napi_string) {
        napi_throw_type_error(env, "ERR_INVALID_ARG_TYPE", "Expected path string argument");
        return false;
    }
    size_t copied = 0;
    if (napi_get_value_string_utf8(env, args[0], buf, cap, &copied) != napi_ok || copied == 0) {
        napi_throw_error(env, "EINVAL", "Empty or invalid path");
        return false;
    }
    return true;
}

static napi_value SteleTryLockFile(napi_env env, napi_callback_info info) {
    char path[4096];
    if (!get_utf8_arg(env, info, path, sizeof(path))) return NULL;

    stl_file_lock_t tmp = STL_FILE_LOCK_INIT;
    int rc = stl_file_lock_try(path, &tmp);
    if (rc == 1) {
        napi_value null_val;
        napi_get_null(env, &null_val);
        return null_val;
    }
    if (rc < 0) {
        int saved = errno;
        napi_throw_error(env, errno_code_str(saved), strerror(saved));
        return NULL;
    }

    stl_file_lock_t *box = (stl_file_lock_t *)malloc(sizeof(*box));
    if (!box) {
        stl_file_lock_release(&tmp);
        napi_throw_error(env, "ENOMEM", "Out of memory allocating lock handle");
        return NULL;
    }
    *box = tmp;

    napi_value ext;
    if (napi_create_external(env, box, SteleFileLockFinalizer, NULL, &ext) != napi_ok) {
        stl_file_lock_release(box);
        free(box);
        napi_throw_error(env, "EIO", "Failed to create lock external");
        return NULL;
    }
    return ext;
}

static napi_value SteleUnlockFile(napi_env env, napi_callback_info info) {
    size_t argc = 1;
    napi_value args[1];
    if (napi_get_cb_info(env, info, &argc, args, NULL, NULL) != napi_ok || argc < 1) {
        napi_value undef;
        napi_get_undefined(env, &undef);
        return undef;
    }
    napi_valuetype t;
    if (napi_typeof(env, args[0], &t) == napi_ok && t == napi_external) {
        void *data = NULL;
        if (napi_get_value_external(env, args[0], &data) == napi_ok && data) {
            stl_file_lock_release((stl_file_lock_t *)data);
        }
    }
    napi_value undef;
    napi_get_undefined(env, &undef);
    return undef;
}

static napi_value SteleIsFileLocked(napi_env env, napi_callback_info info) {
    char path[4096];
    if (!get_utf8_arg(env, info, path, sizeof(path))) return NULL;

    int rc = stl_file_lock_is_held(path);
    if (rc < 0) {
        int saved = errno;
        napi_throw_error(env, errno_code_str(saved), strerror(saved));
        return NULL;
    }
    napi_value res;
    napi_get_boolean(env, rc == 1, &res);
    return res;
}

static napi_value Init(napi_env env, napi_value exports) {
    napi_property_descriptor desc[] = {
        {"nowMs", NULL, SteleNowMs, NULL, NULL, NULL, napi_default, NULL},
        {"selfRssBytes", NULL, SteleSelfRssBytes, NULL, NULL, NULL, napi_default, NULL},
        {"tryLockFile", NULL, SteleTryLockFile, NULL, NULL, NULL, napi_default, NULL},
        {"unlockFile", NULL, SteleUnlockFile, NULL, NULL, NULL, napi_default, NULL},
        {"isFileLocked", NULL, SteleIsFileLocked, NULL, NULL, NULL, napi_default, NULL}
    };
    napi_define_properties(env, exports, sizeof(desc) / sizeof(desc[0]), desc);
    return exports;
}

NAPI_MODULE(NODE_GYP_MODULE_NAME, Init)
