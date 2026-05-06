#ifndef GLOBALDEFINE_H
#define GLOBALDEFINE_H

#include <QObject>

struct SensorData {
    float temperature = 0.0f;
    bool isOnline = false;
};

Q_DECLARE_METATYPE(SensorData)  // 让结构体能在信号槽中传递

#endif