#include <math.h>
#include <string.h>
#include <climits>
#include "dl_base_resize.hpp"
#include "dl_base_conv2d.hpp"
#include "dl_base_depthwise_conv2d.hpp"
#include "dl_base_conv_args.hpp"
#include "dl_base_conv_select.hpp"
#include "dl_base_tie728.h"
#include "dl_module_conv.hpp"

// ============================================================
// 1) Implementacao leve de dl::base::resize (ausente no 4.0.0)
// ============================================================
namespace dl {
namespace base {

template <typename T>
static inline T clip_val(float v) {
  if constexpr (sizeof(T) == 1) {
    if (v > 127.0f) return 127;
    if (v < -128.0f) return -128;
    return (T)lroundf(v);
  } else {
    if (v > 32767.0f) return 32767;
    if (v < -32768.0f) return -32768;
    return (T)lroundf(v);
  }
}

template <typename T>
static void resize_impl(void *args_ptr) {
  auto *a = static_cast<resizeArgsType<T> *>(args_ptr);
  const int ih = a->input_height;
  const int iw = a->input_width;
  const int ic = a->input_channel;
  const int oh = a->output_height;
  const int ow = a->output_width;
  const float q_mult = (float)a->output_scale / (float)(1 << a->output_shift);
  const bool same_q = (a->output_shift == 0 && a->output_scale == 1);

  if (a->resize_mode == RESIZE_NEAREST) {
    for (int oy = 0; oy < oh; oy++) {
      int iy = (int)(oy * a->scale_h_inv);
      if (iy < 0) iy = 0;
      if (iy >= ih) iy = ih - 1;
      for (int ox = 0; ox < ow; ox++) {
        int ix = (int)(ox * a->scale_w_inv);
        if (ix < 0) ix = 0;
        if (ix >= iw) ix = iw - 1;
        const T *src = a->input_element + ((iy * iw + ix) * ic);
        T *dst = a->output_element + ((oy * ow + ox) * ic);
        if (same_q) {
          memcpy(dst, src, ic * sizeof(T));
        } else {
          for (int c = 0; c < ic; c++) dst[c] = clip_val<T>(src[c] * q_mult);
        }
      }
    }
  } else {
    for (int oy = 0; oy < oh; oy++) {
      float fy = a->align_corners ? (oy * a->scale_h_inv) : ((oy + 0.5f) * a->scale_h_inv - 0.5f);
      if (fy < 0.0f) fy = 0.0f;
      if (fy > (float)(ih - 1)) fy = (float)(ih - 1);
      int y0 = (int)fy;
      int y1 = (y0 + 1 < ih) ? (y0 + 1) : y0;
      float wy1 = fy - y0, wy0 = 1.0f - wy1;
      for (int ox = 0; ox < ow; ox++) {
        float fx = a->align_corners ? (ox * a->scale_w_inv) : ((ox + 0.5f) * a->scale_w_inv - 0.5f);
        if (fx < 0.0f) fx = 0.0f;
        if (fx > (float)(iw - 1)) fx = (float)(iw - 1);
        int x0 = (int)fx;
        int x1 = (x0 + 1 < iw) ? (x0 + 1) : x0;
        float wx1 = fx - x0, wx0 = 1.0f - wx1;
        const T *p00 = a->input_element + ((y0 * iw + x0) * ic);
        const T *p01 = a->input_element + ((y0 * iw + x1) * ic);
        const T *p10 = a->input_element + ((y1 * iw + x0) * ic);
        const T *p11 = a->input_element + ((y1 * iw + x1) * ic);
        T *dst = a->output_element + ((oy * ow + ox) * ic);
        for (int c = 0; c < ic; c++) {
          float v = wy0 * (wx0 * p00[c] + wx1 * p01[c]) + wy1 * (wx0 * p10[c] + wx1 * p11[c]);
          dst[c] = clip_val<T>(v * q_mult);
        }
      }
    }
  }
}

template <> void resize<int8_t>(void *args_ptr)  { resize_impl<int8_t>(args_ptr); }
template <> void resize<int16_t>(void *args_ptr) { resize_impl<int16_t>(args_ptr); }

} // namespace base
} // namespace dl

// ============================================================
// 2) Despachante Conv INT8 PIE SIMD (ESP32-S3 TIE728)
//    Usa os kernels oficiais da Espressif (dl_tie728_s8_*.S)
// ============================================================

static void selectS8PieKernels(const dl::base::ConvArgsType &a, bool isDw, dl_kernel_erased_t fn[3]) {
  fn[0] = nullptr;
  fn[1] = nullptr;
  fn[2] = nullptr;

  bool ptrAligned = !(((uintptr_t)a.input_element) & 15) && !(((uintptr_t)a.output_element) & 15);
  bool chAligned = isDw
    ? ((a.input_channel % 16) == 0)
    : (((a.input_channel % 16) == 0) && ((a.output_channel % 16) == 0));
  bool fastOk = ptrAligned && chAligned && (a.mac_shift != INT_MIN) &&
                (a.activation_type == dl::Linear || a.activation_type == dl::ReLU);
  bool isRelu = (a.activation_type == dl::ReLU);

  if (!isDw) {
    // Kernel de borda (hwcn)
    auto hwFn = fastOk
      ? (isRelu ? (dl_kernel_erased_t)&dl_tie728_s8_conv2d_hwcn_relu
                : (dl_kernel_erased_t)&dl_tie728_s8_conv2d_hwcn)
      : (dl_kernel_erased_t)&dl_tie728_s8_unaligned_conv2d_hwcn;
    fn[1] = hwFn;

    if (a.filter_height == 1 && a.filter_width == 1) {
      fn[0] = fastOk
        ? (isRelu ? (dl_kernel_erased_t)&dl_tie728_s8_conv2d_11cn_relu
                  : (dl_kernel_erased_t)&dl_tie728_s8_conv2d_11cn)
        : (dl_kernel_erased_t)&dl_tie728_s8_unaligned_conv2d_11cn;
    } else if (a.filter_height == 3 && a.filter_width == 3) {
      fn[0] = fastOk
        ? (isRelu ? (dl_kernel_erased_t)&dl_tie728_s8_conv2d_33cn_relu
                  : (dl_kernel_erased_t)&dl_tie728_s8_conv2d_33cn)
        : (dl_kernel_erased_t)&dl_tie728_s8_unaligned_conv2d_33cn;
    } else {
      fn[0] = hwFn;
    }
  } else {
    // Depthwise Conv2D
    auto hwFn = fastOk
      ? (isRelu ? (dl_kernel_erased_t)&dl_tie728_s8_depthwise_conv2d_hwc1_relu
                : (dl_kernel_erased_t)&dl_tie728_s8_depthwise_conv2d_hwc1)
      : (dl_kernel_erased_t)&dl_tie728_s8_unaligned_depthwise_conv2d_hwc1;
    fn[1] = hwFn;

    if (a.filter_height == 3 && a.filter_width == 3) {
      fn[0] = fastOk
        ? (isRelu ? (dl_kernel_erased_t)&dl_tie728_s8_depthwise_conv2d_33c1_relu
                  : (dl_kernel_erased_t)&dl_tie728_s8_depthwise_conv2d_33c1)
        : (dl_kernel_erased_t)&dl_tie728_s8_unaligned_depthwise_conv2d_33c1;
    } else {
      fn[0] = hwFn;
    }
  }
}

class ConvS8PieModule : public dl::module::Module {
private:
  std::vector<int> m_dilations;
  std::vector<int> m_strides;
  const int m_group;
  dl::activation_type_t m_act;
  std::vector<int> m_pads;
  bool m_biasReset = false;
  dl_kernel_erased_t m_fn[3] = {};

public:
  ConvS8PieModule(dl::activation_type_t act,
                  std::vector<int> pads,
                  std::vector<int> dilations,
                  std::vector<int> strides,
                  const char *name,
                  int group,
                  dl::quant_type_t qt)
      : Module(name, dl::MODULE_NON_INPLACE, qt),
        m_dilations(dilations),
        m_strides(strides),
        m_group(group),
        m_act(act),
        m_pads(pads) {}

  std::vector<std::vector<int>> get_output_shape(std::vector<std::vector<int>> &input_shapes) override {
    std::vector<int> in_s = input_shapes[0];
    std::vector<int> f_s  = input_shapes[1];
    std::vector<int> out_s = in_s;
    out_s[1] = (in_s[1] + m_pads[0] + m_pads[1] - m_dilations[0] * (f_s[0] - 1) - 1) / m_strides[0] + 1;
    if (in_s.size() == 3) {
      out_s[2] = (m_group == 1) ? f_s[2] : in_s[2];
    } else {
      out_s[2] = (in_s[2] + m_pads[2] + m_pads[3] - m_dilations[1] * (f_s[1] - 1) - 1) / m_strides[1] + 1;
      out_s[3] = (m_group == 1) ? f_s[3] : in_s[3];
    }
    return {out_s};
  }

  void forward_args(void *args) override {
    if (m_group == 1) {
      dl::base::conv2d(args, quant_type, m_fn[0], m_fn[1], m_fn[2]);
    } else {
      dl::base::depthwise_conv2d(args, quant_type, m_fn[0], m_fn[1], m_fn[2]);
    }
  }

  void forward(dl::ModelContext *context, dl::runtime_mode_t mode = dl::RUNTIME_MODE_AUTO) override {
    if (!m_biasReset) {
      if (m_inputs_index.size() == 3) {
        dl::TensorBase *bias = context->get_tensor(m_inputs_index[2]);
        if (bias) bias->reset_bias_layout(quant_type, m_group != 1);
      }
      m_biasReset = true;
    }

    dl::TensorBase *input  = context->get_tensor(m_inputs_index[0]);
    dl::TensorBase *filter = context->get_tensor(m_inputs_index[1]);
    dl::TensorBase *bias   = (m_inputs_index.size() == 3) ? context->get_tensor(m_inputs_index[2]) : nullptr;
    dl::TensorBase *output = context->get_tensor(m_outputs_index[0]);

    dl::base::ConvOpArgs m_args(output, input, m_pads, filter, m_strides, m_dilations,
                                m_group, bias, m_act, nullptr, mode, quant_type);
    int task_size = m_args.size();
    if (task_size < 1) return;

    selectS8PieKernels(m_args.get_args(0), m_group != 1, m_fn);
    if (!m_fn[0]) return;

    if (task_size == 1) {
      forward_args((void *)&m_args.get_args(0));
    } else if (task_size == 2) {
      dl::module::module_forward_dual_core(this, (void *)&m_args.get_args(0), (void *)&m_args.get_args(1));
    }
  }

  static dl::module::Module *deserialize(fbs::FbsModel *fbs_model, std::string node_name) {
    std::vector<int> pads, strides, dilations;
    int group = 1;
    dl::activation_type_t act = dl::Linear;
    dl::quant_type_t qt = dl::QUANT_TYPE_NONE;
    std::string qt_str;

    fbs_model->get_operation_attribute(node_name, "pads", pads);
    fbs_model->get_operation_attribute(node_name, "strides", strides);
    fbs_model->get_operation_attribute(node_name, "dilations", dilations);
    fbs_model->get_operation_attribute(node_name, "group", group);
    fbs_model->get_operation_attribute(node_name, "activation", act);
    if (fbs_model->get_operation_attribute(node_name, "quant_type", qt_str) == ESP_OK && qt_str == "W8A16") {
      qt = dl::QUANT_TYPE_SYMM_W8A16;
    } else {
      fbs_model->get_operation_attribute(node_name, "quant_type", qt);
    }

    if (qt != dl::QUANT_TYPE_SYMM_8BIT) {
      return dl::module::Conv::deserialize(fbs_model, node_name);
    }

    if (pads.size() == 4) {
      pads = {pads[0], pads[2], pads[1], pads[3]};
    } else if (pads.empty()) {
      pads = {0, 0, 0, 0};
    }
    return new ConvS8PieModule(act, pads, dilations, strides, node_name.c_str(), group, qt);
  }
};

// Funcao exposta para registrar o Conv INT8 PIE em vision_ai.h
dl::module::Module *createConvS8PieModule(fbs::FbsModel *fbs_model, std::string node_name) {
  return ConvS8PieModule::deserialize(fbs_model, node_name);
}
