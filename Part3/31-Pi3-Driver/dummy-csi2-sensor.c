// © Copyright 2026 David Dommett
// SPDX-License-Identifier: MIT

#include <linux/device.h>
#include <linux/init.h>
#include <linux/module.h>
#include <linux/of_graph.h>
#include <linux/platform_device.h>
#include <linux/slab.h>
#include <linux/videodev2.h>
#include <media/v4l2-device.h>
#include <media/v4l2-fwnode.h>
#include <media/v4l2-subdev.h>

struct dummy_sensor {
    struct v4l2_subdev sd;
    struct media_pad pad;
    struct v4l2_mbus_framefmt format;
};

static inline struct dummy_sensor *to_dummy_sensor(struct v4l2_subdev *sd) {
    return container_of(sd, struct dummy_sensor, sd);
}

static int dummy_sensor_init_state(struct v4l2_subdev *sd,
                                   struct v4l2_subdev_state *sd_state) {
    struct v4l2_mbus_framefmt *format;

    format = v4l2_subdev_state_get_format(sd_state, 0);
    format->code = MEDIA_BUS_FMT_Y8_1X8;
    format->width = 1440;
    format->height = 576;
    format->field = V4L2_FIELD_NONE;

    return 0;
}

static int dummy_sensor_enum_mbus_code(struct v4l2_subdev *sd,
                                       struct v4l2_subdev_state *sd_state,
                                       struct v4l2_subdev_mbus_code_enum *code) {
    if (code->index > 0) return -EINVAL;
    code->code = MEDIA_BUS_FMT_Y8_1X8;
    return 0;
}

static int dummy_sensor_get_fmt(struct v4l2_subdev *sd,
                                struct v4l2_subdev_state *sd_state,
                                struct v4l2_subdev_format *fmt) {
    fmt->format = *v4l2_subdev_state_get_format(sd_state, fmt->pad);
    return 0;
}

static int dummy_sensor_set_fmt(struct v4l2_subdev *sd,
                                struct v4l2_subdev_state *sd_state,
                                struct v4l2_subdev_format *fmt) {
    struct v4l2_mbus_framefmt *mbus_format;

    mbus_format = v4l2_subdev_state_get_format(sd_state, fmt->pad);
    *mbus_format = fmt->format;
    
    return 0;
}

/* NEW: The missing s_stream handler that satisfies Unicam's stream initialization check */
static int dummy_sensor_s_stream(struct v4l2_subdev *sd, int enable) {
    struct dummy_sensor *sensor = to_dummy_sensor(sd);
    dev_info(sensor->sd.dev, "FPGA dummy stream state changed: %s\n", enable ? "ON" : "OFF");
    return 0;
}

static const struct v4l2_subdev_internal_ops dummy_sensor_internal_ops = {
    .init_state = dummy_sensor_init_state,
};

static const struct v4l2_subdev_pad_ops dummy_sensor_pad_ops = {
    .enum_mbus_code = dummy_sensor_enum_mbus_code,
    .get_fmt = dummy_sensor_get_fmt,
    .set_fmt = dummy_sensor_set_fmt,
};

/* NEW: Registering the streaming handling structure */
static const struct v4l2_subdev_video_ops dummy_sensor_video_ops = {
    .s_stream = dummy_sensor_s_stream,
};

static const struct v4l2_subdev_ops dummy_sensor_ops = {
    .pad = &dummy_sensor_pad_ops,
    .video = &dummy_sensor_video_ops, /* Linked here */
};

static int dummy_sensor_probe(struct platform_device *pdev) {
    struct device *dev = &pdev->dev;
    struct dummy_sensor *sensor;
    int ret;

    sensor = devm_kzalloc(dev, sizeof(*sensor), GFP_KERNEL);
    if (!sensor) return -ENOMEM;

    v4l2_subdev_init(&sensor->sd, &dummy_sensor_ops);
    sensor->sd.internal_ops = &dummy_sensor_internal_ops;
    v4l2_set_subdevdata(&sensor->sd, pdev);
    snprintf(sensor->sd.name, sizeof(sensor->sd.name), "dummy-csi2-sensor");
    
    sensor->sd.dev = dev;
    sensor->sd.flags |= V4L2_SUBDEV_FL_HAS_DEVNODE;
    sensor->pad.flags = MEDIA_PAD_FL_SOURCE;
    
    sensor->format.code = MEDIA_BUS_FMT_Y8_1X8;
    sensor->format.width = 1440;
    sensor->format.height = 576;
    sensor->format.field = V4L2_FIELD_NONE;

    ret = media_entity_pads_init(&sensor->sd.entity, 1, &sensor->pad);
    if (ret) return ret;

    ret = v4l2_subdev_init_finalize(&sensor->sd);
    if (ret) {
        media_entity_cleanup(&sensor->sd.entity);
        return ret;
    }

    ret = v4l2_async_register_subdev(&sensor->sd);
    if (ret) {
        v4l2_subdev_cleanup(&sensor->sd);
        media_entity_cleanup(&sensor->sd.entity);
        return ret;
    }

    platform_set_drvdata(pdev, sensor);
    dev_info(dev, "Platform Dummy FPGA sensor probed successfully with streaming capabilities\n");
    return 0;
}

static int dummy_sensor_remove(struct platform_device *pdev) {
    struct dummy_sensor *sensor = platform_get_drvdata(pdev);
    v4l2_async_unregister_subdev(&sensor->sd);
    v4l2_subdev_cleanup(&sensor->sd);
    media_entity_cleanup(&sensor->sd.entity);
    return 0;
}

static const struct of_device_id dummy_sensor_of_match[] = {
    { .compatible = "raspberrypi,dummy-csi2-sensor" },
    { /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, dummy_sensor_of_match);

static struct platform_driver dummy_sensor_driver = {
    .driver = {
        .name = "dummy-csi2-sensor",
        .of_match_table = dummy_sensor_of_match,
    },
    .probe = dummy_sensor_probe,
    .remove = (void *)dummy_sensor_remove,
};
module_platform_driver(dummy_sensor_driver);

MODULE_AUTHOR("Raspberry Pi Dev");
MODULE_DESCRIPTION("Platform Dummy CSI-2 FPGA Video Streaming Driver");
MODULE_LICENSE("GPL");
