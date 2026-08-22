#!/usr/bin/env python3
import rclpy
from rclpy.node import Node
from sensor_msgs.msg import LaserScan

class LidarDistanceNode(Node):
    def __init__(self):
        super().__init__('lidar_distance_node')
        self.subscription = self.create_subscription(
            LaserScan,
            '/scan',
            self.scan_callback,
            10
        )

    def scan_callback(self, msg):
        if len(msg.ranges) == 0:
            return
        front_index = len(msg.ranges) // 2
        front_distance = msg.ranges[front_index]
        if front_distance == float('inf') or front_distance == float('nan'):
            self.get_logger().info('前方未检测到物体')
        else:
            self.get_logger().info(f'前方物体距离: {front_distance:.3f} 米')

def main(args=None):
    rclpy.init(args=args)
    node = LidarDistanceNode()
    rclpy.spin(node)
    node.destroy_node()
    rclpy.shutdown()

if __name__ == '__main__':
    main()
