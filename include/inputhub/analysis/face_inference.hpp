#pragma once
#include "face.hpp"
#include <QImage>

namespace inputhub::analysis {
class FaceInference {
public:
    explicit FaceInference(const QString& model_directory);
    ~FaceInference();
    FaceLandmarks infer(const QImage& image);
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
