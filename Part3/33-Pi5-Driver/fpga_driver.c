// © Copyright 2026 David Dommett
// SPDX-License-Identifier: MIT

#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/slab.h>
#include <media/v4l2-subdev.h>
#include <media/v4l2-async.h>
#include <media/v4l2-ctrls.h> /* Required for V4L2 controls handlers */

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Your Name");
MODULE_DESCRIPTION("V4L2 Subdevice Driver with Link Freq Control for RPi5 FPGA");
MODULE_VERSION("6.0");

#define FPGA_DEFAULT_WIDTH       1440
#define FPGA_DEFAULT_HEIGHT      576
#define FPGA_DEFAULT_MBUS_CODE   MEDIA_BUS_FMT_Y8_1X8
#define FPGA_DEFAULT_FPS         50

/* Define an array of standard acceptable MIPI Link Frequencies (e.g., 400MHz) */
static const s64 link_freqs[] = {
    348000000LL,
};

struct fpga_state {
    struct v4l2_subdev sd;
    struct media_pad pad;
    struct v4l2_mbus_framefmt format;
    struct v4l2_fract frame_interval;
    struct v4l2_ctrl_handler ctrls; /* Controls state architecture */
    bool streaming;
};

static inline struct fpga_state *to_fpga(struct v4l2_subdev *subdev) {
    return container_of(subdev, struct fpga_state, sd);
}

static int fpga_s_stream(struct v4l2_subdev *sd, int enable)
{
    struct fpga_state *state = to_fpga(sd);
    struct device *dev = sd->dev;

    if (enable) {
        if (state->streaming) return 0;
        dev_info(dev, "FPGA Pipeline: STARTING stream (1440x576 RAW8(GREY) @ 50FPS)\n");
        state->streaming = true;
    } else {
        if (!state->streaming) return 0;
        dev_info(dev, "FPGA Pipeline: STOPPING stream cleanly\n");
        state->streaming = false;
    }
    return 0;
}

static int fpga_get_fmt(struct v4l2_subdev *sd, struct v4l2_subdev_state *sd_state, struct v4l2_subdev_format *format) {
    struct fpga_state *state = to_fpga(sd);
    if (format->which == V4L2_SUBDEV_FORMAT_TRY)
        format->format = *v4l2_subdev_state_get_format(sd_state, format->pad);
    else
        format->format = state->format;
    return 0;
}

static int fpga_set_fmt(struct v4l2_subdev *sd, struct v4l2_subdev_state *sd_state, struct v4l2_subdev_format *format) {
    struct fpga_state *state = to_fpga(sd);
    format->format.width = FPGA_DEFAULT_WIDTH;
    format->format.height = FPGA_DEFAULT_HEIGHT;
    format->format.code = FPGA_DEFAULT_MBUS_CODE;
    format->format.field = V4L2_FIELD_NONE;
    format->format.colorspace = V4L2_COLORSPACE_SRGB;

    if (format->which == V4L2_SUBDEV_FORMAT_TRY)
        *v4l2_subdev_state_get_format(sd_state, format->pad) = format->format;
    else
        state->format = format->format;
    return 0;
}

static int fpga_get_frame_interval(struct v4l2_subdev *sd, struct v4l2_subdev_state *sd_state, struct v4l2_subdev_frame_interval *fi) {
    struct fpga_state *state = to_fpga(sd);
    fi->interval = state->frame_interval;
    return 0;
}

static int fpga_set_frame_interval(struct v4l2_subdev *sd, struct v4l2_subdev_state *sd_state, struct v4l2_subdev_frame_interval *fi) {
    struct fpga_state *state = to_fpga(sd);
    fi->interval.numerator = 1;
    fi->interval.denominator = FPGA_DEFAULT_FPS;
    state->frame_interval = fi->interval;
    return 0;
}

static const struct v4l2_subdev_pad_ops fpga_pad_ops = {
    .get_fmt = fpga_get_fmt,
    .set_fmt = fpga_set_fmt,
    .get_frame_interval = fpga_get_frame_interval,
    .set_frame_interval = fpga_set_frame_interval,
};

static const struct v4l2_subdev_video_ops fpga_video_ops = {
    .s_stream = fpga_s_stream,
};

static const struct v4l2_subdev_ops fpga_subdev_ops = {
    .pad = &fpga_pad_ops,
    .video = &fpga_video_ops,
};

/* Dummy control operation tracking hooks */
static const struct v4l2_ctrl_ops fpga_ctrl_ops = {};

/* 3. Probing Hook */
static int fpga_probe(struct platform_device *pdev) {
    struct device *dev = &pdev->dev;
    struct fpga_state *state;
    int ret;

    dev_info(dev, "FPGA Driver: Probing with V4L2 Controls architecture enabled...\n");

    state = devm_kzalloc(dev, sizeof(*state), GFP_KERNEL);
    if (!state) return -ENOMEM;

    state->format.width = FPGA_DEFAULT_WIDTH;
    state->format.height = FPGA_DEFAULT_HEIGHT;
    state->format.code = FPGA_DEFAULT_MBUS_CODE;
    state->format.field = V4L2_FIELD_NONE;
    state->format.colorspace = V4L2_COLORSPACE_SRGB;
    state->frame_interval.numerator = 1;
    state->frame_interval.denominator = FPGA_DEFAULT_FPS;
    state->streaming = false;

    /* Initialize the Subdevice Base */
    v4l2_subdev_init(&state->sd, &fpga_subdev_ops);
    snprintf(state->sd.name, sizeof(state->sd.name), "fpga-csi-receiver");
    state->sd.flags |= V4L2_SUBDEV_FL_HAS_DEVNODE;
    state->sd.owner = THIS_MODULE;
    state->sd.dev = dev;

    /* Initialize the V4L2 Controls Handler to satisfy RP1 driver clock checks */
    ret = v4l2_ctrl_handler_init(&state->ctrls, 2);
    if (ret) return ret;

    /* Register the READ-ONLY Link Frequency array control */
    v4l2_ctrl_new_int_menu(&state->ctrls, &fpga_ctrl_ops,
                           V4L2_CID_LINK_FREQ,
                           ARRAY_SIZE(link_freqs) - 1,
                           0, link_freqs);

    /* Register a calculated Pixel Rate control companion (400MHz * 2 lanes / 16bpp etc) */
	// 1440 * 576 * 50 =  41472000
    v4l2_ctrl_new_std(&state->ctrls, &fpga_ctrl_ops,
                      V4L2_CID_PIXEL_RATE,
                      41472000, 41472000, 1, 41472000); 
                      //43500000, 43500000, 1, 43500000); // Hardcoded to 43.5 MHz 

    if (state->ctrls.error) {
        ret = state->ctrls.error;
        goto err_ctrls;
    }

    /* Expose the controls from our state structure to the main V4L2 framework */
    state->sd.ctrl_handler = &state->ctrls;

    state->pad.flags = MEDIA_PAD_FL_SOURCE;
    ret = media_entity_pads_init(&state->sd.entity, 1, &state->pad);
    if (ret) goto err_ctrls;

    platform_set_drvdata(pdev, state);

    ret = v4l2_async_register_subdev(&state->sd);
    if (ret) goto err_pads;

    dev_info(dev, "FPGA Driver: Probed successfully.\n");
    return 0;

err_pads:
    media_entity_cleanup(&state->sd.entity);
err_ctrls:
    v4l2_ctrl_handler_free(&state->ctrls);
    return ret;
}

/* 4. Remove Hook */
static int fpga_remove(struct platform_device *pdev) {
    struct fpga_state *state = platform_get_drvdata(pdev);
    if (state) {
        v4l2_async_unregister_subdev(&state->sd);
        media_entity_cleanup(&state->sd.entity);
        v4l2_ctrl_handler_free(&state->ctrls); /* Safe cleanup */
    }
    return 0;
}

static const struct of_device_id fpga_dts_match[] = {
    { .compatible = "myvendor,fpga", },
    { /* Sentinel element */ }
};
MODULE_DEVICE_TABLE(of, fpga_dts_match);

static struct platform_driver fpga_driver = {
    .probe = fpga_probe,
    .remove = (void *)fpga_remove,
    .driver = {
        .name = "rpi5_fpga_driver",
        .owner = THIS_MODULE,
        .of_match_table = fpga_dts_match,
    },
};
module_platform_driver(fpga_driver);
