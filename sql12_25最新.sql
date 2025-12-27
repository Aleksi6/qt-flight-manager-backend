/*
===========================================================
航空管理系统 (FlightSystem) 建表脚本12_25
===========================================================
适配模块：
1. 管理员端 (AdminHandler): 航班增删改查、用户状态切换、订单强制取消
2. 登录注册 (AuthHandler): 哈希加密存储、密保找回、手机号自动生成
3. 航班生成器 (DataGenerator): 自动生成未来航班、机型座位数关联、枢纽航线策略
4. 订单处理 (FlightOrderHandler): 事务锁库存、增值服务、常用联系人自动保存
5. 个人中心 (UserHandler): 详细资料修改、头像/性别/生日、常用联系人管理
===========================================================
*/

-- 1. 建立并切换数据库
CREATE DATABASE IF NOT EXISTS FlightSystem
    CHARACTER SET utf8mb4
    COLLATE utf8mb4_unicode_ci;

USE FlightSystem;

-- 2. 清理现有数据表 (禁用外键检查以防删除报错)
SET FOREIGN_KEY_CHECKS = 0;

DROP TABLE IF EXISTS AdminLog;
DROP TABLE IF EXISTS OrderService;
DROP TABLE IF EXISTS Passenger;
DROP TABLE IF EXISTS `Order`;
DROP TABLE IF EXISTS FrequentPassenger;
DROP TABLE IF EXISTS Flight;
DROP TABLE IF EXISTS Aircraft;
DROP TABLE IF EXISTS Airline;
DROP TABLE IF EXISTS Airport;
DROP TABLE IF EXISTS User;

SET FOREIGN_KEY_CHECKS = 1;

-- =========================================================
-- 3. 核心表结构定义
-- =========================================================

-- 3.1 用户表 (User)
-- 适配 profile 修改、登录角色匹配、密保重置
CREATE TABLE User (
    user_id INT PRIMARY KEY AUTO_INCREMENT,
    username VARCHAR(50) NOT NULL UNIQUE COMMENT '用于 AuthHandler 冲突检测',
    password_hash VARCHAR(255) NOT NULL COMMENT 'SHA256哈希密码',
    phone_number VARCHAR(20) NOT NULL UNIQUE COMMENT '支持自动生成 138 号段',
    
    -- 适配 UserHandler 个人中心字段
    email VARCHAR(100) DEFAULT NULL COMMENT '邮箱',
    gender ENUM('男', '女', '保密') DEFAULT '保密' COMMENT '性别',
    birthday DATE DEFAULT NULL COMMENT '生日',
    
    role TINYINT NOT NULL DEFAULT 0 COMMENT '0:普通用户, 1:管理员',
    is_active TINYINT NOT NULL DEFAULT 1 COMMENT '1:激活, 0:禁用',
    mileage_points INT NOT NULL DEFAULT 0 COMMENT '里程积分',
    
    -- 适配 AuthHandler 密保逻辑
    security_question VARCHAR(255) DEFAULT NULL COMMENT '密保问题',
    security_answer_hash VARCHAR(255) DEFAULT NULL COMMENT '密保答案哈希',
    
    created_at DATETIME DEFAULT CURRENT_TIMESTAMP COMMENT '注册时间',
    INDEX idx_user_auth (username, password_hash),
    INDEX idx_user_status (is_active)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='用户核心表';

-- 3.2 机场表 (Airport)
-- 适配 DataGenerator 枢纽(Hub)逻辑
CREATE TABLE Airport (
    airport_id INT PRIMARY KEY AUTO_INCREMENT,
    airport_name VARCHAR(100) NOT NULL COMMENT '机场名称',
    city_name VARCHAR(50) NOT NULL COMMENT '所在城市',
    iata_code VARCHAR(3) NOT NULL UNIQUE COMMENT '三字代码如 PEK/PVG',
    INDEX idx_airport_city (city_name),
    INDEX idx_airport_iata (iata_code)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='机场基础表';

-- 3.3 航空公司表 (Airline)
-- 适配 DataGenerator 航班号前缀提取
CREATE TABLE Airline (
    airline_id INT PRIMARY KEY AUTO_INCREMENT,
    airline_name VARCHAR(100) NOT NULL COMMENT '航司名称',
    iata_code VARCHAR(2) NOT NULL UNIQUE COMMENT '二字码如 CA/MU',
    logo_url VARCHAR(255) DEFAULT NULL COMMENT 'Logo图片'
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='航空公司表';

-- 3.4 机型表 (Aircraft)
-- 适配 DataGenerator 动态获取 total_seats 约束
CREATE TABLE Aircraft (
    aircraft_id INT PRIMARY KEY AUTO_INCREMENT,
    model_name VARCHAR(50) NOT NULL COMMENT '机型名称',
    total_seats INT NOT NULL COMMENT '生成器通过此字段限制剩余票数',
    seat_layout VARCHAR(10) NOT NULL DEFAULT '3-3' COMMENT '布局'
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='机型表';

-- 3.5 航班表 (Flight)
-- 适配 FlightOrderHandler 多维筛选与 Quick Search
CREATE TABLE Flight (
    flight_id INT PRIMARY KEY AUTO_INCREMENT,
    flight_number VARCHAR(20) NOT NULL COMMENT '航班号',
    origin_airport_id INT NOT NULL,
    destination_airport_id INT NOT NULL,
    airline_id INT NOT NULL,
    aircraft_id INT NOT NULL,
    departure_time DATETIME NOT NULL COMMENT '起飞时间',
    arrival_time DATETIME NOT NULL COMMENT '降落时间',
    price DECIMAL(10, 2) NOT NULL COMMENT '基础票价',
    remaining_seats INT NOT NULL COMMENT '实时余票',
    
    FOREIGN KEY (origin_airport_id) REFERENCES Airport(airport_id),
    FOREIGN KEY (destination_airport_id) REFERENCES Airport(airport_id),
    FOREIGN KEY (airline_id) REFERENCES Airline(airline_id),
    FOREIGN KEY (aircraft_id) REFERENCES Aircraft(aircraft_id),
    
    -- 索引优化：主页快速搜索专用
    INDEX idx_route_search (origin_airport_id, destination_airport_id, departure_time),
    INDEX idx_price_filter (price)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='航班业务表';

-- 3.6 订单表 (Order)
-- 适配 CreateOrder 事务锁与状态中文语义映射
CREATE TABLE `Order` (
    order_id INT PRIMARY KEY AUTO_INCREMENT,
    user_id INT NOT NULL,
    flight_id INT NOT NULL,
    order_status TINYINT NOT NULL DEFAULT 0 COMMENT '0:待支付, 1:已完成, 2:已取消, 3:已退款',
    total_price DECIMAL(10, 2) NOT NULL COMMENT '订单总价',
    points_used INT NOT NULL DEFAULT 0,
    points_earned INT NOT NULL DEFAULT 0,
    created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
    expires_at DATETIME DEFAULT NULL COMMENT '支付过期时间',
    
    FOREIGN KEY (user_id) REFERENCES User(user_id),
    FOREIGN KEY (flight_id) REFERENCES Flight(flight_id),
    INDEX idx_order_user_status (user_id, order_status)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='订单主表';

-- 3.7 乘客表 (Passenger)
-- 适配订单乘机人详情查询
CREATE TABLE Passenger (
    passenger_id INT PRIMARY KEY AUTO_INCREMENT,
    order_id INT NOT NULL COMMENT '归属订单',
    passenger_name VARCHAR(100) NOT NULL COMMENT '乘机人姓名',
    id_card_number VARCHAR(18) NOT NULL COMMENT '证件号',
    seat_number VARCHAR(5) DEFAULT NULL COMMENT '选座号',
    
    FOREIGN KEY (order_id) REFERENCES `Order`(order_id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='乘机人详情表';

-- 3.8 常用乘客表 (FrequentPassenger)
-- 适配 UserHandler 联系人管理与下单保存逻辑
CREATE TABLE FrequentPassenger (
    frequent_passenger_id INT PRIMARY KEY AUTO_INCREMENT,
    user_id INT NOT NULL COMMENT '所属用户',
    name VARCHAR(100) NOT NULL COMMENT '姓名',
    phone VARCHAR(20) DEFAULT NULL COMMENT '联系电话',
    type VARCHAR(20) DEFAULT '成人' COMMENT '乘客类型',
    id_card_number VARCHAR(18) NOT NULL COMMENT '证件号',
    
    FOREIGN KEY (user_id) REFERENCES User(user_id) ON DELETE CASCADE,
    -- 索引：同一用户下相同证件号不可重复添加
    UNIQUE INDEX unq_user_passenger (user_id, id_card_number)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='常用联系人表';

-- 3.9 订单增值服务表 (OrderService)
CREATE TABLE OrderService (
    order_service_id INT PRIMARY KEY AUTO_INCREMENT,
    order_id INT NOT NULL,
    service_name VARCHAR(100) NOT NULL COMMENT '保险/接送机等',
    price DECIMAL(10, 2) NOT NULL COMMENT '服务单价',
    FOREIGN KEY (order_id) REFERENCES `Order`(order_id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='订单增值服务';

-- 3.10 管理员日志表 (AdminLog)
CREATE TABLE AdminLog (
    log_id INT PRIMARY KEY AUTO_INCREMENT,
    admin_user_id INT NOT NULL,
    action_type VARCHAR(50) NOT NULL COMMENT '操作类型',
    details TEXT DEFAULT NULL COMMENT '具体内容',
    log_time DATETIME DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (admin_user_id) REFERENCES User(user_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='系统审计日志';

-- =========================================================
-- 4. 基础测试数据预初始化
-- =========================================================

-- 4.1 管理员 (admin / 密码: 123456)
INSERT INTO User (username, password_hash, phone_number, role, is_active) VALUES 
('admin', '8d969eef6ecad3c29a3a629280e686cf0c3f5d5a86aff3ca12020c923adc6c92', '13800000000', 1, 1);

-- 4.2 枢纽机场 (DataGenerator 生成逻辑依赖项)
INSERT INTO Airport (airport_name, city_name, iata_code) VALUES 
('北京首都国际机场', '北京', 'PEK'),
('上海浦东国际机场', '上海', 'PVG'),
('广州白云国际机场', '广州', 'CAN'),
('深圳宝安国际机场', '深圳', 'SZX');

-- 4.3 核心航司 (DataGenerator 生成逻辑依赖项)
INSERT INTO Airline (airline_name, iata_code) VALUES 
('中国国际航空', 'CA'),
('东方航空', 'MU'),
('南方航空', 'CZ');

-- 4.4 核心机型 (DataGenerator 座位校验依赖项)
INSERT INTO Aircraft (model_name, total_seats, seat_layout) VALUES 
('B737-800', 180, '3-3'),
('A320', 160, '3-3');