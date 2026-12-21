package com.xebra.facear.demo

import android.Manifest
import android.content.pm.PackageManager
import android.graphics.SurfaceTexture
import android.opengl.GLES11Ext
import android.opengl.GLES30
import android.opengl.GLSurfaceView
import android.os.Bundle
import android.util.Log
import android.util.Size
import android.view.Gravity
import android.view.Surface
import android.view.SurfaceHolder
import android.widget.Button
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.SeekBar
import android.widget.TextView
import androidx.appcompat.app.AppCompatActivity
import androidx.camera.core.CameraSelector
import androidx.camera.core.ExperimentalGetImage
import androidx.camera.core.ImageAnalysis
import androidx.camera.core.Preview
import androidx.camera.lifecycle.ProcessCameraProvider
import androidx.core.app.ActivityCompat
import androidx.core.content.ContextCompat
import com.google.mlkit.vision.common.InputImage
import com.google.mlkit.vision.face.FaceDetection
import com.google.mlkit.vision.face.FaceDetectorOptions
import com.google.mlkit.vision.face.FaceLandmark
import com.xebra.facear.EffectHandle
import com.xebra.facear.FaceArEngine
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.concurrent.Executors
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10

class MainActivity : AppCompatActivity() {

    private lateinit var glView: GLSurfaceView
    private val cameraExecutor = Executors.newSingleThreadExecutor()
    private val analysisExecutor = Executors.newSingleThreadExecutor()
    private val engine by lazy { FaceArEngine() }
    private val faceDetector by lazy {
        val opts = FaceDetectorOptions.Builder()
            .setPerformanceMode(FaceDetectorOptions.PERFORMANCE_MODE_FAST)
            .setLandmarkMode(FaceDetectorOptions.LANDMARK_MODE_ALL)
            .build()
        FaceDetection.getClient(opts)
    }

    private var oesTextureId: Int = 0
    private var surfaceTexture: SurfaceTexture? = null
    private var screenBlit: GlScreenBlit? = null
    private val transformMatrix = FloatArray(16)
    private var cameraWidth = 1280
    private var cameraHeight = 720
    private var viewWidth = 0
    private var viewHeight = 0

    private var frameCounter = 0
    private var fpsWindowStartNs = 0L

    private var smoothVal = 0.0f
    private var slimVal = 0.0f
    private var eyeVal = 0.0f
    private var whitenVal = 0.0f

    private var activeEffect: EffectHandle? = null

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        glView = object : GLSurfaceView(this) {
            override fun surfaceDestroyed(holder: SurfaceHolder) {
                queueEvent {
                    screenBlit?.release()
                    screenBlit = null
                    engine.releaseGpu()
                    surfaceTexture?.release()
                    surfaceTexture = null
                }
                super.surfaceDestroyed(holder)
            }
        }
        glView.setEGLContextClientVersion(3)
        glView.setRenderer(object : GLSurfaceView.Renderer {
            override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
                val tex = IntArray(1)
                GLES30.glGenTextures(1, tex, 0)
                oesTextureId = tex[0]
                GLES30.glBindTexture(GLES11Ext.GL_TEXTURE_EXTERNAL_OES, oesTextureId)
                surfaceTexture = SurfaceTexture(oesTextureId).apply {
                    setOnFrameAvailableListener { glView.requestRender() }
                }
                screenBlit = GlScreenBlit()
                fpsWindowStartNs = System.nanoTime()
                runOnUiThread { startCameraIfPermitted() }
            }

            override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
                viewWidth = width
                viewHeight = height
                GLES30.glViewport(0, 0, width, height)
            }

            override fun onDrawFrame(gl: GL10?) {
                val st = surfaceTexture ?: return
                st.updateTexImage()
                st.getTransformMatrix(transformMatrix)

                // SurfaceTexture.getTransformMatrix already rotates into display orientation.
                // Match FBO dimensions to portrait/landscape view orientation so no squishing occurs.
                val isPortraitView = viewHeight > viewWidth
                val processW = if (isPortraitView && cameraWidth > cameraHeight) cameraHeight else cameraWidth
                val processH = if (isPortraitView && cameraWidth > cameraHeight) cameraWidth else cameraHeight

                val outTexId = engine.processExternalTexture(
                    oesTextureId = oesTextureId,
                    width = processW,
                    height = processH,
                    timestampNs = st.timestamp,
                    rotationDegrees = 0,
                    isMirrored = false,
                    transformMatrix = transformMatrix
                )
                if (outTexId > 0) {
                    GLES30.glBindFramebuffer(GLES30.GL_FRAMEBUFFER, 0)
                    GLES30.glViewport(0, 0, viewWidth, viewHeight)
                    screenBlit?.draw(outTexId, processW, processH, viewWidth, viewHeight)
                }

                frameCounter++
                val now = System.nanoTime()
                val elapsedNs = now - fpsWindowStartNs
                if (elapsedNs >= 1_000_000_000L) {
                    val fps = frameCounter * 1e9 / elapsedNs
                    Log.i("FaceARDemo", String.format("Preview FPS: %.1f (%dx%d)", fps, cameraWidth, cameraHeight))
                    frameCounter = 0
                    fpsWindowStartNs = now
                }
            }
        })
        glView.renderMode = GLSurfaceView.RENDERMODE_WHEN_DIRTY

        val root = FrameLayout(this)
        root.addView(glView)

        val panel = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(32, 24, 32, 32)
            setBackgroundColor(0x66000000)
        }
        fun addSlider(label: String, initial: Float, onChange: (Float) -> Unit) {
            val tv = TextView(this).apply {
                text = "$label: ${(initial * 100).toInt()}%"
                setTextColor(0xFFFFFFFF.toInt())
                textSize = 12f
            }
            val bar = SeekBar(this).apply {
                max = 100
                progress = (initial * 100).toInt()
                setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
                    override fun onProgressChanged(sb: SeekBar?, p: Int, fromUser: Boolean) {
                        val v = p / 100f
                        tv.text = "$label: $p%"
                        onChange(v)
                        engine.setBeauty(
                            skinSmooth = smoothVal,
                            faceSlim = slimVal,
                            eyeEnlarge = eyeVal,
                            whiten = whitenVal
                        )
                    }
                    override fun onStartTrackingTouch(sb: SeekBar?) {}
                    override fun onStopTrackingTouch(sb: SeekBar?) {}
                })
            }
            panel.addView(tv)
            panel.addView(bar)
        }
        addSlider("Skin Smooth", smoothVal) { smoothVal = it }
        addSlider("Face Slim", slimVal) { slimVal = it }
        addSlider("Eye Enlarge", eyeVal) { eyeVal = it }
        addSlider("Whiten", whitenVal) { whitenVal = it }

        val lp = FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.MATCH_PARENT,
            FrameLayout.LayoutParams.WRAP_CONTENT,
            Gravity.BOTTOM
        )
        root.addView(panel, lp)

        // Top effect selector bar to visually test Step 05 GPU Effect Passes
        val effectBar = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_HORIZONTAL
            setPadding(16, 48, 16, 16)
            setBackgroundColor(0x55000000)
        }
        val effectSpecs = listOf(
            "None" to null,
            "2D Sticker" to """{"version":1,"name":"2D Sticker","nodes":[{"id":"s1","type":"sprite_2d","anchor":"forehead","scale":1.1,"enabled":true}],"triggers":[]}""",
            "Makeup" to """{"version":1,"name":"Makeup","nodes":[{"id":"m1","type":"makeup","anchor":"mouth","opacity":0.75,"enabled":true}],"triggers":[]}""",
            "3D Glasses" to """{"version":1,"name":"3D Glasses","nodes":[{"id":"a1","type":"accessory_3d","anchor":"eye_bridge","scale":1.05,"depth_occlusion":true,"enabled":true}],"triggers":[]}"""
        )
        for ((label, json) in effectSpecs) {
            val btn = Button(this).apply {
                text = label
                textSize = 11f
                setOnClickListener {
                    glView.queueEvent {
                        activeEffect?.let { engine.unloadEffect(it) }
                        activeEffect = null
                        if (json != null) {
                            val f = File(cacheDir, "${label.replace(" ", "_")}.far")
                            f.writeText(json)
                            activeEffect = engine.loadEffect(f.absolutePath)
                        }
                    }
                }
            }
            effectBar.addView(btn)
        }
        val topLp = FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.MATCH_PARENT,
            FrameLayout.LayoutParams.WRAP_CONTENT,
            Gravity.TOP
        )
        root.addView(effectBar, topLp)

        setContentView(root)
        engine.setBeauty(skinSmooth = smoothVal, whiten = whitenVal)
    }

    private fun startCameraIfPermitted() {
        if (ContextCompat.checkSelfPermission(this, Manifest.permission.CAMERA)
            != PackageManager.PERMISSION_GRANTED
        ) {
            ActivityCompat.requestPermissions(this, arrayOf(Manifest.permission.CAMERA), 1001)
            return
        }
        bindCamera()
    }

    override fun onRequestPermissionsResult(
        requestCode: Int,
        permissions: Array<out String>,
        grantResults: IntArray
    ) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults)
        if (requestCode == 1001 && grantResults.firstOrNull() == PackageManager.PERMISSION_GRANTED) {
            bindCamera()
        }
    }

    @androidx.annotation.OptIn(ExperimentalGetImage::class)
    private fun bindCamera() {
        val providerFuture = ProcessCameraProvider.getInstance(this)
        providerFuture.addListener({
            val provider = providerFuture.get()
            val preview = Preview.Builder()
                .setTargetResolution(Size(1280, 720))
                .build()

            preview.setSurfaceProvider { request ->
                cameraWidth = request.resolution.width
                cameraHeight = request.resolution.height
                val st = surfaceTexture ?: return@setSurfaceProvider
                st.setDefaultBufferSize(cameraWidth, cameraHeight)
                val surface = Surface(st)
                request.provideSurface(surface, cameraExecutor) { surface.release() }
            }

            val analysis = ImageAnalysis.Builder()
                .setTargetResolution(Size(720, 1280))
                .setBackpressureStrategy(ImageAnalysis.STRATEGY_KEEP_ONLY_LATEST)
                .build()

            analysis.setAnalyzer(analysisExecutor) { imageProxy ->
                val mediaImage = imageProxy.image
                if (mediaImage == null) {
                    imageProxy.close()
                    return@setAnalyzer
                }
                val rot = imageProxy.imageInfo.rotationDegrees
                val uprightW = if (rot == 90 || rot == 270) imageProxy.height.toFloat() else imageProxy.width.toFloat()
                val uprightH = if (rot == 90 || rot == 270) imageProxy.width.toFloat() else imageProxy.height.toFloat()
                val tsNs = imageProxy.imageInfo.timestamp

                val input = InputImage.fromMediaImage(mediaImage, rot)
                faceDetector.process(input)
                    .addOnSuccessListener { faces ->
                        val face = faces.firstOrNull()
                        if (face == null) {
                            engine.updateFace(tsNs, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f)
                        } else {
                            val b = face.boundingBox
                            // Front camera preview is mirrored horizontally -> 1.0f - x
                            val bx = 1.0f - (b.right / uprightW)
                            val by = b.top / uprightH
                            val bw = b.width() / uprightW
                            val bh = b.height() / uprightH

                            fun lm(type: Int, fbX: Float, fbY: Float): Pair<Float, Float> {
                                val p = face.getLandmark(type)?.position ?: return fbX to fbY
                                return (1.0f - p.x / uprightW) to (p.y / uprightH)
                            }
                            val (lex, ley) = lm(FaceLandmark.RIGHT_EYE, bx + bw * 0.35f, by + bh * 0.38f)
                            val (rex, rey) = lm(FaceLandmark.LEFT_EYE, bx + bw * 0.65f, by + bh * 0.38f)
                            val (nx, ny) = lm(FaceLandmark.NOSE_BASE, bx + bw * 0.5f, by + bh * 0.55f)
                            val (mlx, mly) = lm(FaceLandmark.MOUTH_LEFT, bx + bw * 0.38f, by + bh * 0.72f)
                            val (mrx, mry) = lm(FaceLandmark.MOUTH_RIGHT, bx + bw * 0.62f, by + bh * 0.72f)
                            val mx = (mlx + mrx) * 0.5f
                            val my = (mly + mry) * 0.5f
                            val cx = bx + bw * 0.5f
                            val cy = by + bh * 0.94f

                            // Front camera preview is mirrored, so negate headEulerAngleZ for screen roll
                            val rollDeg = -face.headEulerAngleZ

                            engine.updateFace(
                                tsNs, 0.95f,
                                bx, by, bw, bh,
                                lex, ley, rex, rey, nx, ny, mx, my, cx, cy,
                                rollDeg
                            )
                        }
                    }
                    .addOnCompleteListener {
                        imageProxy.close()
                    }
            }

            provider.unbindAll()
            provider.bindToLifecycle(this, CameraSelector.DEFAULT_FRONT_CAMERA, preview, analysis)
        }, ContextCompat.getMainExecutor(this))
    }

    override fun onDestroy() {
        super.onDestroy()
        faceDetector.close()
        engine.close()
        cameraExecutor.shutdown()
        analysisExecutor.shutdown()
    }
}

private class GlScreenBlit {
    private val program: Int
    private val quadBuffer = ByteBuffer.allocateDirect(16 * 4)
        .order(ByteOrder.nativeOrder())
        .asFloatBuffer()
        .apply {
            put(floatArrayOf(
                -1f, -1f, 0f, 0f,
                 1f, -1f, 1f, 0f,
                -1f,  1f, 0f, 1f,
                 1f,  1f, 1f, 1f
            ))
            position(0)
        }

    init {
        val vs = compile(GLES30.GL_VERTEX_SHADER, """
            #version 300 es
            layout(location = 0) in vec2 aPos;
            layout(location = 1) in vec2 aUv;
            out vec2 vUv;
            void main() {
                gl_Position = vec4(aPos, 0.0, 1.0);
                vUv = aUv;
            }
        """.trimIndent())
        val fs = compile(GLES30.GL_FRAGMENT_SHADER, """
            #version 300 es
            precision mediump float;
            uniform sampler2D uTex;
            in vec2 vUv;
            out vec4 fragColor;
            void main() {
                fragColor = texture(uTex, vUv);
            }
        """.trimIndent())
        program = GLES30.glCreateProgram().also {
            GLES30.glAttachShader(it, vs)
            GLES30.glAttachShader(it, fs)
            GLES30.glLinkProgram(it)
            GLES30.glDeleteShader(vs)
            GLES30.glDeleteShader(fs)
        }
    }

    fun draw(textureId: Int, texWidth: Int, texHeight: Int, viewWidth: Int, viewHeight: Int) {
        if (texWidth <= 0 || texHeight <= 0 || viewWidth <= 0 || viewHeight <= 0) return

        // Center-crop UV fitting so camera aspect ratio never stretches on screen
        val texAspect = texWidth.toFloat() / texHeight.toFloat()
        val viewAspect = viewWidth.toFloat() / viewHeight.toFloat()
        var uMin = 0f
        var uMax = 1f
        var vMin = 0f
        var vMax = 1f
        if (viewAspect < texAspect) {
            val crop = (1f - viewAspect / texAspect) * 0.5f
            uMin = crop
            uMax = 1f - crop
        } else if (viewAspect > texAspect) {
            val crop = (1f - texAspect / viewAspect) * 0.5f
            vMin = crop
            vMax = 1f - crop
        }
        quadBuffer.position(0)
        quadBuffer.put(floatArrayOf(
            -1f, -1f, uMin, vMin,
             1f, -1f, uMax, vMin,
            -1f,  1f, uMin, vMax,
             1f,  1f, uMax, vMax
        ))

        GLES30.glUseProgram(program)
        GLES30.glActiveTexture(GLES30.GL_TEXTURE0)
        GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, textureId)
        GLES30.glUniform1i(GLES30.GL_TEXTURE_2D.let { GLES30.glGetUniformLocation(program, "uTex") }, 0)

        quadBuffer.position(0)
        GLES30.glEnableVertexAttribArray(0)
        GLES30.glVertexAttribPointer(0, 2, GLES30.GL_FLOAT, false, 16, quadBuffer)
        quadBuffer.position(2)
        GLES30.glEnableVertexAttribArray(1)
        GLES30.glVertexAttribPointer(1, 2, GLES30.GL_FLOAT, false, 16, quadBuffer)

        GLES30.glDrawArrays(GLES30.GL_TRIANGLE_STRIP, 0, 4)
        GLES30.glDisableVertexAttribArray(0)
        GLES30.glDisableVertexAttribArray(1)
        GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, 0)
        GLES30.glUseProgram(0)
    }

    fun release() {
        GLES30.glDeleteProgram(program)
    }

    private fun compile(type: Int, src: String): Int {
        val shader = GLES30.glCreateShader(type)
        GLES30.glShaderSource(shader, src)
        GLES30.glCompileShader(shader)
        return shader
    }
}
