/* Deterministic zero-allocation Gaussian Naive Bayes parameters (ESP32 TCS3200/TCS34725) */
#ifndef NAIVE_BAYES_WEIGHTS_H
#define NAIVE_BAYES_WEIGHTS_H
#define NB_NUM_CLASSES 2
#define NB_NUM_FEATURES 3
static const float NB_LOG_PRIOR[2] = {-0.693147f, -0.693147f};
static const float NB_MEAN[2][3] = {{151.3296f, 182.8130f, 161.2282f}, {229.4538f, 292.6206f, 254.8514f}};
static const float NB_VAR[2][3] = {{184.1287f, 307.4894f, 461.1221f}, {169.7500f, 149.6064f, 202.0873f}};
#endif /* NAIVE_BAYES_WEIGHTS_H */
