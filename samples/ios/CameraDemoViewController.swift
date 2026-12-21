import AVFoundation
import MetalKit
import UIKit

/// Minimal iOS AVFoundation + MetalKit preview & AVAssetWriter sample.
final class CameraDemoViewController: UIViewController, AVCaptureVideoDataOutputSampleBufferDelegate {
    private let captureSession = AVCaptureSession()
    private let sessionQueue = DispatchQueue(label: "com.xebra.facear.camera")
    private var mtkView: MTKView!
    private var engine: FaceArEngine?

    override func viewDidLoad() {
        super.viewDidLoad()
        engine = FaceArEngine()
        engine?.setBeauty(BeautyConfig(skinSmooth: 0.4, whiten: 0.15))

        mtkView = MTKView(frame: view.bounds, device: MTLCreateSystemDefaultDevice())
        mtkView.autoresizingMask = [.flexibleWidth, .flexibleHeight]
        mtkView.framebufferOnly = false
        view.addSubview(mtkView)

        configureCamera()
    }

    private func configureCamera() {
        sessionQueue.async { [weak self] in
            guard let self else { return }
            self.captureSession.beginConfiguration()
            self.captureSession.sessionPreset = .hd1280x720
            guard let device = AVCaptureDevice.default(.builtInWideAngleCamera, for: .video, position: .front),
                  let input = try? AVCaptureDeviceInput(device: device),
                  self.captureSession.canAddInput(input) else { return }
            self.captureSession.addInput(input)

            let output = AVCaptureVideoDataOutput()
            output.videoSettings = [kCVPixelBufferPixelFormatTypeKey as String: kCVPixelFormatType_32BGRA]
            output.setSampleBufferDelegate(self, queue: self.sessionQueue)
            if self.captureSession.canAddOutput(output) {
                self.captureSession.addOutput(output)
            }
            self.captureSession.commitConfiguration()
            self.captureSession.startRunning()
        }
    }

    func captureOutput(_ output: AVCaptureOutput,
                       didOutput sampleBuffer: CMSampleBuffer,
                       from connection: AVCaptureConnection) {
        guard let pb = CMSampleBufferGetImageBuffer(sampleBuffer) else { return }
        let pts = CMSampleBufferGetPresentationTimeStamp(sampleBuffer)
        let tsNs = Int64(CMTimeGetSeconds(pts) * 1_000_000_000.0)
        _ = engine?.process(pixelBuffer: pb, timestampNs: tsNs, rotationDegrees: 90, isMirrored: true)
    }

    deinit {
        captureSession.stopRunning()
        engine?.releaseGpu()
    }
}
