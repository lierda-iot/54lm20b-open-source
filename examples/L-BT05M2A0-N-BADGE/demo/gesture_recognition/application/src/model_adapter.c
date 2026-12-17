#include "gesture.h"
#include <errno.h>
#include <math.h>
#include <zephyr/logging/log.h>
#include <nrf_edgeai/rt/nrf_edgeai_runtime.h>
#include "nrf_edgeai_generated/nrf_edgeai_user_model.h"

LOG_MODULE_REGISTER(badge_model, LOG_LEVEL_INF);

static nrf_edgeai_t *s_model;
static uint16_t s_remaining;

/* 98030 v20 分段回放确认下标依次对应训练标签 2、3、4。 */
static const enum gesture s_labels[CLASS_COUNT] = { LEFT, RIGHT, DOUBLE_SHAKE };

int init_model(void)
{
    s_model = nrf_edgeai_user_model_98030();
    if (NULL == s_model) {
        return -ENODEV;
    }
    if (!nrf_edgeai_is_runtime_compatible(s_model) ||
        NRF_EDGEAI_INPUT_I16 != nrf_edgeai_input_type(s_model) ||
        AXES != nrf_edgeai_uniq_inputs_num(s_model) ||
        WINDOW != nrf_edgeai_input_window_size(s_model) ||
        SHIFT != s_model->input.window_shift ||
        CLASS_COUNT != nrf_edgeai_model_outputs_num(s_model)) {
        LOG_ERR("模型配置不匹配，运行库 %x 模型 %x",
                nrf_edgeai_runtime_version().combined, s_model->metadata.version.combined);
        return -EINVAL;
    }
    s_remaining = WINDOW;
    const int rc = nrf_edgeai_init(s_model);
    if (NRF_EDGEAI_ERR_SUCCESS != rc) {
        LOG_ERR("初始化错误 %d", rc);
        return -EIO;
    }
    LOG_INF("Neuton 98030 v20，运行库 %x 模型 %x，窗口 %u 步长 %u",
            nrf_edgeai_runtime_version().combined, s_model->metadata.version.combined,
            WINDOW, SHIFT);
    return 0;
}

int feed_model(int16_t *xyz, struct prediction *p)
{
    if (NULL == xyz || NULL == p || NULL == s_model || 0 == s_remaining) {
        return -EINVAL;
    }
    const int rc = nrf_edgeai_feed_inputs(s_model, xyz, AXES);
    --s_remaining;
    if (NRF_EDGEAI_ERR_INPROGRESS == rc && 0 != s_remaining) {
        return 0;
    }
    if (NRF_EDGEAI_ERR_SUCCESS != rc || 0 != s_remaining) {
        LOG_ERR("分窗异常 code=%d remaining=%u", rc, (unsigned int)s_remaining);
        return -EIO;
    }
    s_remaining = SHIFT;
    if (NRF_EDGEAI_ERR_SUCCESS != nrf_edgeai_run_inference(s_model)) {
        return -EIO;
    }
    const uint16_t index = s_model->decoded_output.classif.predicted_class;
    const float *probs = s_model->decoded_output.classif.probabilities.p_f32;
    if (CLASS_COUNT != s_model->decoded_output.classif.num_classes ||
        index >= CLASS_COUNT || NULL == probs) {
        return -ERANGE;
    }
    *p = (struct prediction){.action = s_labels[index], .best = probs[index]};
    for (int i = 0; i < CLASS_COUNT; ++i) {
        if (!isfinite(probs[i]) || probs[i] < 0.0f || probs[i] > 1.0f) {
            return -ERANGE;
        }
        if (i != index && probs[i] > p->second) {
            p->second = probs[i];
        }
    }
    write_debug("PCT,%u,%u,%u", (unsigned)(100 * probs[0] + 0.5f),
                (unsigned)(100 * probs[1] + 0.5f), (unsigned)(100 * probs[2] + 0.5f));
    return 1;
}
