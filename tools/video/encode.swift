// SPDX-License-Identifier: GPL-3.0-only
// FMPC3000: 2026 FMPC3000 contributors
// The videos' encoder (docs/superpowers/plans/2026-12-09-fmpc3000-videos.md): raw BGRA frames on stdin (W x H x 4
// bytes each, as tools/video/compose.py writes them) and a 16-bit PCM WAV into an H.264 + AAC MP4. AVFoundation only.
//   swiftc -O tools/video/encode.swift -o build/video/encode
//   compose.py ... | build/video/encode W H FPS AUDIO.wav OUT.mp4
import AVFoundation
import Foundation

func fail(_ s: String) -> Never { FileHandle.standardError.write((s + "\n").data(using: .utf8)!); exit(1) }

let a = CommandLine.arguments
guard a.count == 6, let W = Int(a[1]), let H = Int(a[2]), let FPS = Int32(a[3]) else {
    fail("usage: encode W H FPS AUDIO.wav OUT.mp4")
}
let out = URL(fileURLWithPath: a[5])
try? FileManager.default.removeItem(at: out)
guard let writer = try? AVAssetWriter(outputURL: out, fileType: .mp4) else { fail("encode: cannot write \(a[5])") }

let bitrate = Int(ProcessInfo.processInfo.environment["ENCODE_BITRATE"] ?? "") ??   // (a lighter copy: the site's)
    (W * H >= 1920 * 1080 ? 14_000_000 : 8_000_000)
let vin = AVAssetWriterInput(mediaType: .video, outputSettings: [
    AVVideoCodecKey: AVVideoCodecType.h264, AVVideoWidthKey: W, AVVideoHeightKey: H,
    AVVideoCompressionPropertiesKey: [AVVideoAverageBitRateKey: bitrate, AVVideoProfileLevelKey: AVVideoProfileLevelH264HighAutoLevel,
                                      AVVideoMaxKeyFrameIntervalKey: Int(FPS) * 2],
    AVVideoColorPropertiesKey: [AVVideoColorPrimariesKey: AVVideoColorPrimaries_ITU_R_709_2,
                                AVVideoTransferFunctionKey: AVVideoTransferFunction_ITU_R_709_2,
                                AVVideoYCbCrMatrixKey: AVVideoYCbCrMatrix_ITU_R_709_2]])
vin.expectsMediaDataInRealTime = false
let adaptor = AVAssetWriterInputPixelBufferAdaptor(assetWriterInput: vin, sourcePixelBufferAttributes: [
    kCVPixelBufferPixelFormatTypeKey as String: kCVPixelFormatType_32BGRA,
    kCVPixelBufferWidthKey as String: W, kCVPixelBufferHeightKey as String: H])
writer.add(vin)

// the WAV: 16-bit PCM, its fmt and data chunks
guard let wav = try? Data(contentsOf: URL(fileURLWithPath: a[4])) else { fail("encode: cannot read \(a[4])") }
func u32(_ o: Int) -> Int { Int(wav[o]) | Int(wav[o + 1]) << 8 | Int(wav[o + 2]) << 16 | Int(wav[o + 3]) << 24 }
func u16(_ o: Int) -> Int { Int(wav[o]) | Int(wav[o + 1]) << 8 }
var p = 12, rate = 0, ch = 0, pcm = Data()
while p + 8 <= wav.count {
    let id = String(data: wav[p..<p + 4], encoding: .ascii) ?? "", n = u32(p + 4)
    if id == "fmt " { ch = u16(p + 10); rate = u32(p + 12); if u16(p + 22) != 16 { fail("encode: the WAV must be 16-bit") } }
    if id == "data" { pcm = Data(wav[(p + 8)..<min(p + 8 + n, wav.count)]) }
    p += 8 + n + (n & 1)
}
if rate == 0 || pcm.isEmpty { fail("encode: no PCM in \(a[4])") }
let ain = AVAssetWriterInput(mediaType: .audio, outputSettings: [
    AVFormatIDKey: kAudioFormatMPEG4AAC, AVSampleRateKey: rate, AVNumberOfChannelsKey: ch, AVEncoderBitRateKey: 256_000])
ain.expectsMediaDataInRealTime = false
writer.add(ain)

writer.startWriting()
writer.startSession(atSourceTime: .zero)

// audio: 1024-frame sample buffers
var asbd = AudioStreamBasicDescription(mSampleRate: Float64(rate), mFormatID: kAudioFormatLinearPCM,
                                       mFormatFlags: kLinearPCMFormatFlagIsSignedInteger | kLinearPCMFormatFlagIsPacked,
                                       mBytesPerPacket: UInt32(2 * ch), mFramesPerPacket: 1, mBytesPerFrame: UInt32(2 * ch),
                                       mChannelsPerFrame: UInt32(ch), mBitsPerChannel: 16, mReserved: 0)
var afmt: CMAudioFormatDescription?
CMAudioFormatDescriptionCreate(allocator: nil, asbd: &asbd, layoutSize: 0, layout: nil, magicCookieSize: 0, magicCookie: nil,
                               extensions: nil, formatDescriptionOut: &afmt)
let frameBytes = 2 * ch, totalFrames = pcm.count / frameBytes
var aAt = 0
func feedAudio() {
    while ain.isReadyForMoreMediaData && aAt < totalFrames {
        let n = min(1024, totalFrames - aAt)
        var block: CMBlockBuffer?
        let bytes = n * frameBytes
        CMBlockBufferCreateWithMemoryBlock(allocator: nil, memoryBlock: nil, blockLength: bytes, blockAllocator: nil,
                                           customBlockSource: nil, offsetToData: 0, dataLength: bytes, flags: 0, blockBufferOut: &block)
        pcm.withUnsafeBytes { raw in
            _ = CMBlockBufferReplaceDataBytes(with: raw.baseAddress! + aAt * frameBytes,
                                              blockBuffer: block!, offsetIntoDestination: 0, dataLength: bytes)
        }
        var sb: CMSampleBuffer?
        CMAudioSampleBufferCreateReadyWithPacketDescriptions(allocator: nil, dataBuffer: block!, formatDescription: afmt!,
                                                            sampleCount: n, presentationTimeStamp: CMTime(value: CMTimeValue(aAt), timescale: CMTimeScale(rate)),
                                                            packetDescriptions: nil, sampleBufferOut: &sb)
        ain.append(sb!)
        aAt += n
    }
    if aAt >= totalFrames && !audioDone { ain.markAsFinished(); audioDone = true }
}
var audioDone = false

// video: frames from stdin
let size = W * H * 4
let stdin = FileHandle.standardInput
var frame: Int64 = 0
while true {
    var buf = Data()
    while buf.count < size {
        let d = stdin.readData(ofLength: size - buf.count)
        if d.isEmpty { break }
        buf.append(d)
    }
    if buf.count < size { break }
    while !vin.isReadyForMoreMediaData { feedAudio(); usleep(1000) }
    var pb: CVPixelBuffer?
    CVPixelBufferPoolCreatePixelBuffer(nil, adaptor.pixelBufferPool!, &pb)
    CVPixelBufferLockBaseAddress(pb!, [])
    let dst = CVPixelBufferGetBaseAddress(pb!)!, stride = CVPixelBufferGetBytesPerRow(pb!)
    buf.withUnsafeBytes { src in
        for y in 0..<H { memcpy(dst + y * stride, src.baseAddress! + y * W * 4, W * 4) }
    }
    CVPixelBufferUnlockBaseAddress(pb!, [])
    adaptor.append(pb!, withPresentationTime: CMTime(value: frame, timescale: FPS))
    frame += 1
    feedAudio()
}
vin.markAsFinished()
while !audioDone { feedAudio(); usleep(1000) }
let done = DispatchSemaphore(value: 0)
writer.finishWriting { done.signal() }
done.wait()
if writer.status != .completed { fail("encode: \(writer.error?.localizedDescription ?? "failed")") }
print("encode: \(frame) frames, \(String(format: "%.2f", Double(frame) / Double(FPS))) s, audio \(String(format: "%.2f", Double(totalFrames) / Double(rate))) s -> \(a[5])")
