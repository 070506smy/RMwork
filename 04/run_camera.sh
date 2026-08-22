#!/bin/bash

# === 检查并加载驱动 ===
echo "=== 检查摄像头驱动 ==="
if ! lsmod | grep -q uvcvideo; then
    echo "uvcvideo 驱动未加载，正在加载..."
    sudo modprobe uvcvideo
    sleep 1
else
    echo "uvcvideo 驱动已加载"
fi

# === 检查设备是否存在 ===
echo ""
echo "=== 检查摄像头设备 ==="
if [ ! -e /dev/video0 ]; then
    echo "错误: /dev/video0 不存在！"
    echo "请检查："
    echo "  1. 摄像头是否正确连接"
    echo "  2. 虚拟机是否已捕获 USB 设备"
    echo "  3. 尝试重新插拔摄像头"
    exit 1
else
    echo "摄像头设备 /dev/video0 存在 ✅"
fi

# === 设置摄像头参数 ===
echo ""
echo "=== 设置摄像头参数 ==="
v4l2-ctl -d /dev/video0 --set-fmt-video=width=640,height=480,pixelformat=MJPG
v4l2-ctl -d /dev/video0 --set-parm=30

# === 验证摄像头设置 ===
echo ""
echo "=== 验证摄像头设置 ==="
v4l2-ctl -d /dev/video0 --all | grep -E "Width|Height|Pixel Format|Frames per second"

# === 加载 ROS2 环境 ===
echo ""
echo "=== 加载 ROS2 环境 ==="
source ~/ros2_ws/install/setup.bash

# === 启动摄像头发布节点 ===
echo ""
echo "=== 启动摄像头发布节点（后台运行） ==="
ros2 run color_detection camera_publisher &

# 等待摄像头节点完全启动
sleep 2

# === 启动颜色检测节点 ===
echo ""
echo "=== 启动颜色检测节点 ==="
ros2 run color_detection color_detector
