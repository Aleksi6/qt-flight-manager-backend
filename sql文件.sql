-- ==========================================
-- 1. 创建全新的独立数据库 FlightSystem
-- ==========================================
-- 如果数据库已存在则不创建，避免覆盖；如果需要重置，请先手动 DROP DATABASE FlightSystem;
CREATE DATABASE IF NOT EXISTS FlightSystem
    CHARACTER SET utf8mb4
    COLLATE utf8mb4_unicode_ci;

-- 切换到新数据库，确保后续操作都在此库中进行，不影响旧的 StudentDBPro
USE FlightSystem;

-- ==========================================
-- 2. 创建核心实体表
-- ==========================================

-- 2.1 用户表 (User)
-- 用于存储乘客和管理员信息
CREATE TABLE IF NOT EXISTS User (
    user_id INT PRIMARY KEY AUTO_INCREMENT COMMENT '用户唯一ID',
    username VARCHAR(50) NOT NULL UNIQUE COMMENT '用户名',
    password_hash VARCHAR(255) NOT NULL COMMENT '哈希后的密码 (生产环境请勿存明文)',
    phone_number VARCHAR(20) NOT NULL UNIQUE COMMENT '手机号',
    role TINYINT NOT NULL DEFAULT 0 COMMENT '角色 (0: 乘客, 1: 管理员)',
    is_active TINYINT NOT NULL DEFAULT 1 COMMENT '账户状态 (1: 激活, 0: 禁用)',
    mileage_points INT NOT NULL DEFAULT 0 COMMENT '里程积分',
    security_question VARCHAR(255) NULL COMMENT '密保问题',
    security_answer_hash VARCHAR(255) NULL COMMENT '密保答案哈希',
    created_at DATETIME DEFAULT CURRENT_TIMESTAMP COMMENT '注册时间'
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='用户表';

-- 2.2 机场表 (Airport)
-- 基础数据，用于航班起降地
CREATE TABLE IF NOT EXISTS Airport (
    airport_id INT PRIMARY KEY AUTO_INCREMENT COMMENT '机场唯一ID',
    airport_name VARCHAR(100) NOT NULL COMMENT '机场全名 (如 北京首都国际机场)',
    city_name VARCHAR(50) NOT NULL COMMENT '所在城市 (如 北京)',
    iata_code VARCHAR(3) NOT NULL UNIQUE COMMENT '机场三字代码 (如 PEK)'
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='机场表';

-- 2.3 航空公司表 (Airline)
-- 基础数据，用于展示航司信息
CREATE TABLE IF NOT EXISTS Airline (
    airline_id INT PRIMARY KEY AUTO_INCREMENT COMMENT '航司唯一ID',
    airline_name VARCHAR(100) NOT NULL COMMENT '航司名称 (如 中国国际航空)',
    iata_code VARCHAR(2) NOT NULL UNIQUE COMMENT '航司二字代码 (如 CA)',
    logo_url VARCHAR(255) NULL COMMENT 'Logo图片路径'
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='航空公司表';

-- 2.4 机型表 (Aircraft)
-- 基础数据，决定座位数
CREATE TABLE IF NOT EXISTS Aircraft (
    aircraft_id INT PRIMARY KEY AUTO_INCREMENT COMMENT '机型唯一ID',
    model_name VARCHAR(50) NOT NULL COMMENT '机型名称 (如 波音737-800)',
    total_seats INT NOT NULL COMMENT '总座位数',
    seat_layout VARCHAR(10) NOT NULL DEFAULT '3-3' COMMENT '座位布局'
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='机型表';

-- 2.5 航班表 (Flight)
-- 核心业务表，关联了机场、航司和机型
CREATE TABLE IF NOT EXISTS Flight (
    flight_id INT PRIMARY KEY AUTO_INCREMENT COMMENT '航班唯一ID',
    flight_number VARCHAR(20) NOT NULL COMMENT '航班号 (如 CA101)',
    origin_airport_id INT NOT NULL COMMENT '出发机场ID',
    destination_airport_id INT NOT NULL COMMENT '目的机场ID',
    airline_id INT NOT NULL COMMENT '航司ID',
    aircraft_id INT NOT NULL COMMENT '机型ID',
    departure_time DATETIME NOT NULL COMMENT '起飞时间',
    arrival_time DATETIME NOT NULL COMMENT '降落时间',
    price DECIMAL(10, 2) NOT NULL COMMENT '基础票价',
    remaining_seats INT NOT NULL COMMENT '剩余座位数',
    
    -- 外键约束，确保数据完整性
    FOREIGN KEY (origin_airport_id) REFERENCES Airport(airport_id),
    FOREIGN KEY (destination_airport_id) REFERENCES Airport(airport_id),
    FOREIGN KEY (airline_id) REFERENCES Airline(airline_id),
    FOREIGN KEY (aircraft_id) REFERENCES Aircraft(aircraft_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='航班表';

-- 2.6 订单表 (Order)
-- 注意：Order 是 SQL 关键字，必须使用反引号 `Order` 包裹
CREATE TABLE IF NOT EXISTS `Order` (
    order_id INT PRIMARY KEY AUTO_INCREMENT COMMENT '订单唯一ID',
    user_id INT NOT NULL COMMENT '下单用户ID',
    flight_id INT NOT NULL COMMENT '预订航班ID',
    order_status TINYINT NOT NULL DEFAULT 0 COMMENT '0:待支付, 1:已完成, 2:已取消, 3:已退款',
    total_price DECIMAL(10, 2) NOT NULL COMMENT '订单总价',
    points_used INT NOT NULL DEFAULT 0 COMMENT '使用的积分',
    points_earned INT NOT NULL DEFAULT 0 COMMENT '获得的积分',
    created_at DATETIME DEFAULT CURRENT_TIMESTAMP COMMENT '下单时间',
    expires_at DATETIME NULL COMMENT '支付过期时间',
    
    FOREIGN KEY (user_id) REFERENCES User(user_id),
    FOREIGN KEY (flight_id) REFERENCES Flight(flight_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='订单表';

-- 2.7 乘客表 (Passenger)
-- 实际乘机人，隶属于订单
CREATE TABLE IF NOT EXISTS Passenger (
    passenger_id INT PRIMARY KEY AUTO_INCREMENT COMMENT '乘客记录ID',
    order_id INT NOT NULL COMMENT '所属订单ID',
    passenger_name VARCHAR(100) NOT NULL COMMENT '乘客姓名',
    id_card_number VARCHAR(18) NOT NULL COMMENT '身份证号',
    seat_number VARCHAR(5) NULL COMMENT '座位号 (如 12A)',
    
    -- 级联删除：如果订单被删，乘客信息也一起删
    FOREIGN KEY (order_id) REFERENCES `Order`(order_id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='乘客表';

-- 2.8 常用乘客表 (FrequentPassenger)
-- 用户的个人地址簿
CREATE TABLE IF NOT EXISTS FrequentPassenger (
    frequent_passenger_id INT PRIMARY KEY AUTO_INCREMENT COMMENT '常用乘客ID',
    user_id INT NOT NULL COMMENT '所属用户ID',
    name VARCHAR(100) NOT NULL COMMENT '姓名',
    id_card_number VARCHAR(18) NOT NULL COMMENT '身份证号',
    
    FOREIGN KEY (user_id) REFERENCES User(user_id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='常用乘客表';

-- 2.9 订单增值服务表 (OrderService)
CREATE TABLE IF NOT EXISTS OrderService (
    order_service_id INT PRIMARY KEY AUTO_INCREMENT COMMENT '服务ID',
    order_id INT NOT NULL COMMENT '所属订单ID',
    service_name VARCHAR(100) NOT NULL COMMENT '服务名称 (如 保险)',
    price DECIMAL(10, 2) NOT NULL COMMENT '服务价格',
    
    FOREIGN KEY (order_id) REFERENCES `Order`(order_id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='订单增值服务表';

-- 2.10 管理员日志表 (AdminLog)
CREATE TABLE IF NOT EXISTS AdminLog (
    log_id INT PRIMARY KEY AUTO_INCREMENT COMMENT '日志ID',
    admin_user_id INT NOT NULL COMMENT '操作员ID',
    action_type VARCHAR(50) NOT NULL COMMENT '操作类型',
    details TEXT NULL COMMENT '操作详情',
    log_time DATETIME DEFAULT CURRENT_TIMESTAMP COMMENT '操作时间',
    
    FOREIGN KEY (admin_user_id) REFERENCES User(user_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='管理员日志表';

-- ==========================================
-- 3. 初始化基础测试数据
-- ==========================================

-- 3.1 插入测试用户
-- admin: 密码 123456 (SHA256哈希)
-- user: 密码 123456 (SHA256哈希)
INSERT INTO User (username, password_hash, phone_number, role) VALUES 
('admin', '8d969eef6ecad3c29a3a629280e686cf0c3f5d5a86aff3ca12020c923adc6c92', '13800138000', 1),
('test_user', '8d969eef6ecad3c29a3a629280e686cf0c3f5d5a86aff3ca12020c923adc6c92', '13900139000', 0);

-- 3.2 插入机场数据
INSERT INTO Airport (airport_name, city_name, iata_code) VALUES 
('北京首都国际机场', '北京', 'PEK'),
('上海虹桥国际机场', '上海', 'SHA'),
('广州白云国际机场', '广州', 'CAN'),
('成都天府国际机场', '成都', 'TFU');

-- 3.3 插入航司数据
INSERT INTO Airline (airline_name, iata_code) VALUES 
('中国国际航空', 'CA'),
('东方航空', 'MU'),
('南方航空', 'CZ'),
('四川航空', '3U');

-- 3.4 插入机型数据
INSERT INTO Aircraft (model_name, total_seats, seat_layout) VALUES 
('波音737-800', 160, '3-3'),
('空客A320', 150, '3-3'),
('空客A330', 280, '2-4-2');

-- 3.5 插入测试航班
-- 航班1: CA101 北京->上海
-- 航班2: MU505 上海->广州
INSERT INTO Flight (flight_number, origin_airport_id, destination_airport_id, airline_id, aircraft_id, departure_time, arrival_time, price, remaining_seats) VALUES 
('CA101', 1, 2, 1, 1, '2025-12-01 08:00:00', '2025-12-01 10:15:00', 1200.00, 160),
('MU505', 2, 3, 2, 2, '2025-12-01 09:30:00', '2025-12-01 12:00:00', 980.00, 150);

-- 3.6 插入一个测试订单 (关联用户2和航班1)
INSERT INTO `Order` (user_id, flight_id, order_status, total_price) VALUES
(2, 1, 0, 1200.00);

USE FlightSystem;

-- 插入国内 Top 10 热门机场
INSERT IGNORE INTO Airport (airport_name, city_name, iata_code) VALUES 
('北京首都国际机场', '北京', 'PEK'),
('北京大兴国际机场', '北京', 'PKX'),
('上海浦东国际机场', '上海', 'PVG'),
('上海虹桥国际机场', '上海', 'SHA'),
('广州白云国际机场', '广州', 'CAN'),
('深圳宝安国际机场', '深圳', 'SZX'),
('成都天府国际机场', '成都', 'TFU'),
('成都双流国际机场', '成都', 'CTU'),
('昆明长水国际机场', '昆明', 'KMG'),
('西安咸阳国际机场', '西安', 'XIY'),
('重庆江北国际机场', '重庆', 'CKG'),
('杭州萧山国际机场', '杭州', 'HGH'),
('南京禄口国际机场', '南京', 'NKG'),
('厦门高崎国际机场', '厦门', 'XMN'),
('长沙黄花国际机场', '长沙', 'CSX'),
('武汉天河国际机场', '武汉', 'WUH');
-- 插入国内主要航空公司
INSERT IGNORE INTO Airline (airline_name, iata_code) VALUES 
('中国国际航空', 'CA'),
('中国东方航空', 'MU'),
('中国南方航空', 'CZ'),
('海南航空', 'HU'),
('四川航空', '3U'),
('深圳航空', 'ZH'),
('厦门航空', 'MF'),
('春秋航空', '9C'),
('吉祥航空', 'HO'),
('山东航空', 'SC');
-- 插入常见机型
INSERT IGNORE INTO Aircraft (model_name, total_seats, seat_layout) VALUES 
('波音737-800', 160, '3-3'),
('波音737-MAX', 170, '3-3'),
('波音787-9', 290, '3-3-3'),
('波音777-300ER', 310, '3-4-3'),
('空客A320', 150, '3-3'),
('空客A321', 190, '3-3'),
('空客A330-300', 300, '2-4-2'),
('空客A350-900', 320, '3-3-3'),
('中国商飞C919', 168, '3-3'),
('中国商飞ARJ21', 90, '2-3');

USE FlightSystem;

SELECT * FROM Airline;

SELECT COUNT(*) FROM Flight;

-- 查看生成的航班详情（包含城市名和航司名）
SELECT 
    f.flight_number,
    f.departure_time,
    f.price,
    dep.city_name AS from_city,
    arr.city_name AS to_city,
    al.airline_name
FROM Flight f
JOIN Airport dep ON f.origin_airport_id = dep.airport_id
JOIN Airport arr ON f.destination_airport_id = arr.airport_id
JOIN Airline al ON f.airline_id = al.airline_id
ORDER BY f.flight_id DESC
LIMIT 20;

-- 1. 禁用外键检查（防止删除报错）
SET FOREIGN_KEY_CHECKS = 0;

-- 2. 清空业务表
TRUNCATE TABLE Passenger;
TRUNCATE TABLE `Order`;
TRUNCATE TABLE FrequentPassenger;

-- 3. 清空核心数据表 (关键！清除重复的“成都”机场)
TRUNCATE TABLE Flight;
TRUNCATE TABLE Airport;  -- 必须清空，让代码重新插入唯一的一份
TRUNCATE TABLE Airline;  -- 顺便清洗航司
TRUNCATE TABLE Aircraft;

-- 4. 恢复外键检查
SET FOREIGN_KEY_CHECKS = 1;