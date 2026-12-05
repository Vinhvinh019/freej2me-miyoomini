//
// Created by woesss on 11.07.2020.
//

#include "utils.h"

#include <EGL/egl.h>
#include <cstdint>
#include <cstdio>
#include <vector>

#if defined(__aarch64__) || defined(__ARM_NEON)
#include <arm_neon.h>
#endif

static inline void swizzleRGBAtoBGRA(const uint8_t* src, uint8_t* dst, size_t num_pixels) {
    size_t i = 0;
#if defined(__aarch64__) || defined(__ARM_NEON)
    for (; i + 16 <= num_pixels; i += 16) {
        uint8x16x4_t px = vld4q_u8(src + i * 4);
        uint8x16_t tmp = px.val[0];
        px.val[0] = px.val[2];
        px.val[2] = tmp;
        vst4q_u8(dst + i * 4, px);
    }
#endif
    for (; i < num_pixels; ++i) {
        size_t off = i * 4;
        uint8_t r = src[off + 0];
        uint8_t g = src[off + 1];
        uint8_t b = src[off + 2];
        uint8_t a = src[off + 3];
        dst[off + 0] = b;
        dst[off + 1] = g;
        dst[off + 2] = r;
        dst[off + 3] = a;
    }
}

#if defined(USE_GBM)
#include <gbm.h>
#include <fcntl.h>
struct gbm_device *gbm_device;
//struct gbm_surface *gbm_surface;
int g_device_fd;
#endif


#ifdef __cplusplus
extern "C" {
#endif


JNIEXPORT jlong JNICALL Java_com_mascotcapsule_micro3d_v3_Utils_getDisplay
  (JNIEnv *, jclass)
{
	EGLDisplay g_display;
	#if defined(USE_GBM)
	g_device_fd = open("/dev/dri/card0", O_RDWR | O_CLOEXEC | O_NOCTTY | O_NONBLOCK);
	gbm_device = gbm_create_device (g_device_fd);
	g_display = eglGetDisplay(gbm_device);
	#else
	g_display = eglGetDisplay(EGL_DEFAULT_DISPLAY);	
	#endif

	if(g_display == EGL_NO_DISPLAY)							//失败返回 EGL_NO_DISPLAY
	{
		printf("[native]  Init g_Display Failed\n");
	}
	
	return (uintptr_t)g_display;
}

JNIEXPORT void JNICALL Java_com_mascotcapsule_micro3d_v3_Utils_fillBuffer
        (JNIEnv *env, jclass /*clazz*/,
         jobject buffer, jobject vertices, jintArray indices) {
    auto bufPtr = static_cast<Vec3f *>(env->GetDirectBufferAddress(buffer));
    jsize len = env->GetArrayLength(indices);
    auto indexPtr = env->GetIntArrayElements(indices, nullptr);
    auto vertPtr = static_cast<Vec3f *>(env->GetDirectBufferAddress(vertices));
    for (int i = 0; i < len; ++i) {
        auto src = &vertPtr[indexPtr[i]];
        auto dst = bufPtr++;
        dst->x = src->x;
        dst->y = src->y;
        dst->z = src->z;
    }
    env->ReleaseIntArrayElements(indices, indexPtr, 0);
}

//Canvas类调用
JNIEXPORT void JNICALL Java_com_mascotcapsule_micro3d_v3_Utils_glReadPixels
        (JNIEnv *env, jclass ,
         jint x, jint y, jint width, jint height, jintArray bitmap_buffer, jint bwidth, jint bstride) {
    if (width <= 0 || height <= 0 || bitmap_buffer == nullptr) return;

    uint8_t *pixels_base = reinterpret_cast<uint8_t *>(env->GetPrimitiveArrayCritical(bitmap_buffer, nullptr));
    if (!pixels_base) return;

    const uint32_t bw = static_cast<uint32_t>(bwidth);
    const uint32_t bs = static_cast<uint32_t>(bstride);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);

    if (x == 0 && static_cast<uint32_t>(width) == bw && bs == bw * 4) {
        glReadPixels(x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels_base + (size_t)bs * (size_t)y);
    } else {
        // Single glReadPixels call into reusable scratch buffer (avoids height separate GPU stalls!)
        static thread_local std::vector<uint8_t> scratch;
        size_t needed = (size_t)width * (size_t)height * 4;
        if (scratch.size() < needed) scratch.resize(needed);

        glReadPixels(x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, scratch.data());

        const size_t row_bytes = (size_t)width * 4;
        uint8_t *dst = pixels_base + (size_t)x * 4 + (size_t)bs * (size_t)y;
        const uint8_t *src = scratch.data();
        for (int i = 0; i < height; ++i) {
            std::memcpy(dst, src, row_bytes);
            dst += bs;
            src += row_bytes;
        }
    }
    env->ReleasePrimitiveArrayCritical(bitmap_buffer, pixels_base, 0);
}

JNIEXPORT void JNICALL Java_com_mascotcapsule_micro3d_v3_Utils_glReadPixelsARGB
        (JNIEnv *env, jclass,
         jint x, jint y, jint width, jint height, jintArray argb_buffer, jint bwidth, jint bstride) {
    if (width <= 0 || height <= 0 || argb_buffer == nullptr) return;

    uint8_t *pixels_base = reinterpret_cast<uint8_t *>(env->GetPrimitiveArrayCritical(argb_buffer, nullptr));
    if (!pixels_base) return;

    const uint32_t bw = static_cast<uint32_t>(bwidth);
    const uint32_t bs = static_cast<uint32_t>(bstride);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);

    if (x == 0 && static_cast<uint32_t>(width) == bw && bs == bw * 4) {
        uint8_t *dst = pixels_base + (size_t)bs * (size_t)y;
        glReadPixels(x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, dst);
        swizzleRGBAtoBGRA(dst, dst, (size_t)width * (size_t)height);
    } else {
        static thread_local std::vector<uint8_t> scratch;
        size_t needed = (size_t)width * (size_t)height * 4;
        if (scratch.size() < needed) scratch.resize(needed);

        glReadPixels(x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, scratch.data());

        uint8_t *dst = pixels_base + (size_t)x * 4 + (size_t)bs * (size_t)y;
        const uint8_t *src = scratch.data();
        const size_t row_bytes = (size_t)width * 4;
        for (int i = 0; i < height; ++i) {
            swizzleRGBAtoBGRA(src, dst, (size_t)width);
            dst += bs;
            src += row_bytes;
        }
    }
    env->ReleasePrimitiveArrayCritical(argb_buffer, pixels_base, 0);
}

JNIEXPORT void JNICALL
Java_com_mascotcapsule_micro3d_v3_Utils_transform(JNIEnv *env, jclass /*clazz*/,
                                                  jobject src_vertices,
                                                  jobject dst_vertices,
                                                  jobject src_normals,
                                                  jobject dst_normals,
                                                  jobject aBones,
                                                  jfloatArray action_matrices) {
    auto srcVert = static_cast<Vec3f *>(env->GetDirectBufferAddress(src_vertices));
    auto dstVert = static_cast<Vec3f *>(env->GetDirectBufferAddress(dst_vertices));
    Vec3f *srcNorm;
    Vec3f *dstNorm;
    if (src_normals == nullptr) {
        srcNorm = nullptr;
        dstNorm = nullptr;
    } else {
        srcNorm = static_cast<Vec3f *>(env->GetDirectBufferAddress(src_normals));
        dstNorm = static_cast<Vec3f *>(env->GetDirectBufferAddress(dst_normals));
    }
    auto bones = static_cast<Bone *>(env->GetDirectBufferAddress(aBones));
    jlong bonesLen = env->GetDirectBufferCapacity(aBones) / sizeof(Bone);
    jsize actionsLen = 0;
    float *actionsPtr = nullptr;
    Matrix *actions = nullptr;
    if (action_matrices != nullptr) {
        actionsPtr = env->GetFloatArrayElements(action_matrices, nullptr);
        actionsLen = env->GetArrayLength(action_matrices) / 12;
        actions = reinterpret_cast<Matrix *>(actionsPtr);
    }
    static thread_local std::vector<Matrix> tmp_vec;
    if (tmp_vec.size() < (size_t)bonesLen) {
        tmp_vec.resize((size_t)bonesLen);
    }
    Matrix *tmp = tmp_vec.data();
    for (int i = 0; i < bonesLen; ++i) {
        Bone *bone = &bones[i];
        int parent = bone->parent;
        Matrix *matrix = &tmp[i];
        if (parent == -1) {
            memcpy(matrix, &bone->matrix, sizeof(Matrix));
        } else {
            multiplyMM(matrix, &tmp[parent], &bone->matrix);
        }
        if (i < actionsLen) {
            multiplyMM(matrix, matrix, actions++);
        }
        auto boneLen = bone->length;
        for (int j = 0; j < boneLen; ++j) {
            multiplyMV(dstVert++, srcVert++, matrix);

            if (srcNorm != nullptr) {
                multiplyMN(dstNorm++, srcNorm++, matrix);
            }
        }
    }
    if (action_matrices != nullptr) {
        env->ReleaseFloatArrayElements(action_matrices, actionsPtr, 0);
    }
}

static void multiplyMM(Matrix *m, Matrix *lm, Matrix *rm) {
    float l00 = lm->m00;
    float l01 = lm->m01;
    float l02 = lm->m02;
    float l10 = lm->m10;
    float l11 = lm->m11;
    float l12 = lm->m12;
    float l20 = lm->m20;
    float l21 = lm->m21;
    float l22 = lm->m22;
    float r00 = rm->m00;
    float r01 = rm->m01;
    float r02 = rm->m02;
    float r03 = rm->m03;
    float r10 = rm->m10;
    float r11 = rm->m11;
    float r12 = rm->m12;
    float r13 = rm->m13;
    float r20 = rm->m20;
    float r21 = rm->m21;
    float r22 = rm->m22;
    float r23 = rm->m23;

    m->m00 = l00 * r00 + l01 * r10 + l02 * r20;
    m->m01 = l00 * r01 + l01 * r11 + l02 * r21;
    m->m02 = l00 * r02 + l01 * r12 + l02 * r22;
    m->m03 = l00 * r03 + l01 * r13 + l02 * r23 + lm->m03;
    m->m10 = l10 * r00 + l11 * r10 + l12 * r20;
    m->m11 = l10 * r01 + l11 * r11 + l12 * r21;
    m->m12 = l10 * r02 + l11 * r12 + l12 * r22;
    m->m13 = l10 * r03 + l11 * r13 + l12 * r23 + lm->m13;
    m->m20 = l20 * r00 + l21 * r10 + l22 * r20;
    m->m21 = l20 * r01 + l21 * r11 + l22 * r21;
    m->m22 = l20 * r02 + l21 * r12 + l22 * r22;
    m->m23 = l20 * r03 + l21 * r13 + l22 * r23 + lm->m23;
}

static void multiplyMV(Vec3f *dst, Vec3f *src, Matrix *matrix) {
    float x = src->x;
    float y = src->y;
    float z = src->z;
    dst->x = x * matrix->m00 + y * matrix->m01 + z * matrix->m02 + matrix->m03;
    dst->y = x * matrix->m10 + y * matrix->m11 + z * matrix->m12 + matrix->m13;
    dst->z = x * matrix->m20 + y * matrix->m21 + z * matrix->m22 + matrix->m23;
}

static void multiplyMN(Vec3f *dst, Vec3f *src, Matrix *matrix) {
    float x = src->x;
    float y = src->y;
    float z = src->z;
    dst->x = x * matrix->m00 + y * matrix->m01 + z * matrix->m02;
    dst->y = x * matrix->m10 + y * matrix->m11 + z * matrix->m12;
    dst->z = x * matrix->m20 + y * matrix->m21 + z * matrix->m22;
}

#ifdef __cplusplus
}
#endif
