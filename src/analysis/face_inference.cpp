#include "inputhub/analysis/face_inference.hpp"
#include <stdexcept>
#ifdef INPUTHUB_HAS_ONNX
// Manual initialization keeps ONNX Runtime optional even at process startup.
#define ORT_API_MANUAL_INIT
#include <onnxruntime_cxx_api.h>
#include <QLibrary>
#include <QDir>
#endif

namespace inputhub::analysis {
#ifdef INPUTHUB_HAS_ONNX
struct FaceInference::Impl {
    QLibrary library{"onnxruntime"};
    std::unique_ptr<Ort::Env> env;
    std::unique_ptr<Ort::Session> detection,landmarks;
    explicit Impl(const QString& directory) {
        using GetApi=const OrtApiBase*(ORT_API_CALL*)();
        auto get=reinterpret_cast<GetApi>(library.resolve("OrtGetApiBase"));
        if(!get)throw std::runtime_error("Optional ONNX CPU runtime unavailable");
        const auto api=get()->GetApi(ORT_API_VERSION);
        if(!api)throw std::runtime_error("Optional ONNX runtime API version mismatch");
        Ort::InitApi(api);
        env=std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_ERROR,"inputhub-face");
        Ort::SessionOptions options;options.SetIntraOpNumThreads(1);options.SetInterOpNumThreads(1);
        options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
#ifdef _WIN32
        const auto detector=QDir(directory).filePath("mnv3_detection_opt.onnx").toStdWString();
        const auto model=QDir(directory).filePath("lm_model0_opt.onnx").toStdWString();
#else
        const auto detector=QDir(directory).filePath("mnv3_detection_opt.onnx").toStdString();
        const auto model=QDir(directory).filePath("lm_model0_opt.onnx").toStdString();
#endif
        detection=std::make_unique<Ort::Session>(*env,detector.c_str(),options);
        landmarks=std::make_unique<Ort::Session>(*env,model.c_str(),options);
    }
    static std::vector<Ort::Value> run(Ort::Session& session,const QImage& image) {
        const auto rgb=image.scaled(224,224,Qt::IgnoreAspectRatio,Qt::SmoothTransformation).convertToFormat(QImage::Format_RGB888);
        std::vector<float> tensor(3*224*224);
        const float mean[]{.485f,.456f,.406f},deviation[]{.229f,.224f,.225f};
        for(int y=0;y<224;++y)for(int x=0;x<224;++x)for(int c=0;c<3;++c)
            tensor[c*224*224+y*224+x]=(rgb.constScanLine(y)[x*3+c]/255.f-mean[c])/deviation[c];
        const std::array<int64_t,4> shape{1,3,224,224};
        auto memory=Ort::MemoryInfo::CreateCpu(OrtArenaAllocator,OrtMemTypeDefault);
        auto value=Ort::Value::CreateTensor<float>(memory,tensor.data(),tensor.size(),shape.data(),shape.size());
        Ort::AllocatorWithDefaultOptions allocator;
        auto input=session.GetInputNameAllocated(0,allocator);
        std::vector<Ort::AllocatedStringPtr> owned;std::vector<const char*> names;
        for(size_t i=0;i<session.GetOutputCount();++i)owned.push_back(session.GetOutputNameAllocated(i,allocator));
        for(auto& name:owned)names.push_back(name.get());
        const char* inputs[]{input.get()};
        return session.Run(Ort::RunOptions{nullptr},inputs,&value,1,names.data(),names.size());
    }
};
FaceInference::FaceInference(const QString& directory):impl_(std::make_unique<Impl>(directory)){}
FaceInference::~FaceInference()=default;
FaceLandmarks FaceInference::infer(const QImage& image) {
    FaceLandmarks face;if(image.isNull())return face;
    const auto results=Impl::run(*impl_->detection,image);
    if(results.empty()||results[0].GetTensorTypeAndShapeInfo().GetElementCount()!=2*56*56)
        throw std::runtime_error("Unexpected face detector shape");
    const auto* detection=results[0].GetTensorData<float>();
    const int index=static_cast<int>(std::max_element(detection,detection+56*56)-detection);
    if(detection[index]<.6)return face;
    const double radius=detection[56*56+index]*112;
    const double sx=image.width()/224.,sy=image.height()/224.;
    QRect crop(int((index%56*4-radius*1.2)*sx),int((index/56*4-radius*1.25)*sy),int(2.4*radius*sx),int(2.5*radius*sy));
    crop=crop.intersected(image.rect());if(crop.width()<16||crop.height()<16)return face;
    const auto lms=Impl::run(*impl_->landmarks,image.copy(crop));
    constexpr int plane=28*28;
    if(lms.empty()||lms[0].GetTensorTypeAndShapeInfo().GetElementCount()!=198*plane)
        throw std::runtime_error("Unexpected landmark model shape");
    const auto* data=lms[0].GetTensorData<float>();double confidence=0;
    auto offset=[](float p){const double v=std::clamp(double(p),1e-7,1.-1e-7);return 223*std::log(v/(1-v))/16;};
    for(int i=0;i<66;++i){const auto* heat=data+i*plane;const int k=int(std::max_element(heat,heat+plane)-heat);
        confidence+=heat[k];
        const double y=223.*(k/28)/27+offset(data[(66+i)*plane+k]);
        const double x=223.*(k%28)/27+offset(data[(132+i)*plane+k]);
        face.points[i]={(crop.x()+x*crop.width()/224)/image.width(),(crop.y()+y*crop.height()/224)/image.height()};
    }
    face.confidence=std::clamp(confidence/66,0.,1.);face.present=face.confidence>=.6;return face;
}
#else
struct FaceInference::Impl{};
FaceInference::FaceInference(const QString&){throw std::runtime_error("Optional face inference was not built");}
FaceInference::~FaceInference()=default;
FaceLandmarks FaceInference::infer(const QImage&){return {};}
#endif
}
