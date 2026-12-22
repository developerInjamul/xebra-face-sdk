package com.xebra.facear.demo

import android.Manifest
import android.content.pm.PackageManager
import android.content.res.ColorStateList
import android.graphics.SurfaceTexture
import android.graphics.drawable.GradientDrawable
import android.opengl.GLES11Ext
import android.opengl.GLES30
import android.opengl.GLSurfaceView
import android.os.Build
import android.os.Bundle
import android.util.Log
import android.util.Size
import android.view.Gravity
import android.view.Surface
import android.view.SurfaceHolder
import android.view.View
import android.view.WindowInsets
import android.widget.FrameLayout
import android.widget.HorizontalScrollView
import android.widget.LinearLayout
import android.widget.SeekBar
import android.widget.TextView
import androidx.appcompat.app.AppCompatActivity
import androidx.camera.core.AspectRatio
import androidx.camera.core.CameraSelector
import androidx.camera.core.ExperimentalGetImage
import androidx.camera.core.ImageAnalysis
import androidx.camera.core.Preview
import androidx.camera.lifecycle.ProcessCameraProvider
import androidx.core.app.ActivityCompat
import androidx.core.content.ContextCompat
import com.google.mlkit.vision.common.InputImage
import com.google.mlkit.vision.facemesh.FaceMeshDetection
import com.google.mlkit.vision.facemesh.FaceMeshDetectorOptions
import kotlin.math.atan2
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
        val opts = FaceMeshDetectorOptions.Builder()
            .setUseCase(FaceMeshDetectorOptions.FACE_MESH)
            .build()
        FaceMeshDetection.getClient(opts)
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

        fun dp(v: Int): Int = (v * resources.displayMetrics.density).toInt()
        fun pillBg(fillColor: Int, strokeColor: Int = 0x00000000, radiusDp: Int = 18): GradientDrawable {
            return GradientDrawable().apply {
                shape = GradientDrawable.RECTANGLE
                cornerRadius = dp(radiusDp).toFloat()
                setColor(fillColor)
                if (strokeColor != 0) setStroke(dp(1), strokeColor)
            }
        }

        // Top effect selector bar (scrollable pills, status-bar inset safe, active highlight)
        val effectScroll = HorizontalScrollView(this).apply {
            isHorizontalScrollBarEnabled = false
            clipToPadding = false
            setPadding(dp(12), dp(12), dp(12), dp(8))
        }
        val effectBar = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
        }
        effectScroll.addView(effectBar)

        val effectSpecs = listOf(
            "None" to null,
            "2D Sticker" to """{"version":1,"name":"2D Sticker","nodes":[{"id":"s1","type":"sprite_2d","anchor":"forehead","scale":1.1,"enabled":true}],"triggers":[]}""",
            "Makeup" to """{"version":1,"name":"Makeup","nodes":[{"id":"m1","type":"makeup","anchor":"mouth","opacity":0.75,"enabled":true}],"triggers":[]}""",
            "3D Glasses" to """{"version":1,"name":"3D Glasses","nodes":[{"id":"a1","type":"accessory_3d","anchor":"eye_bridge","scale":1.05,"depth_occlusion":true,"enabled":true}],"triggers":[]}"""
        )
        val effectButtons = mutableListOf<TextView>()
        var selectedEffectIdx = 0
        fun refreshEffectPills() {
            effectButtons.forEachIndexed { idx, tv ->
                val active = idx == selectedEffectIdx
                tv.background = pillBg(
                    if (active) 0xFF38BDF8.toInt() else 0x88141822.toInt(),
                    if (active) 0xFF7DD3FC.toInt() else 0x44FFFFFF
                )
                tv.setTextColor(if (active) 0xFF0B1120.toInt() else 0xFFFFFFFF.toInt())
            }
        }
        effectSpecs.forEachIndexed { idx, (label, json) ->
            val pill = TextView(this).apply {
                text = label
                textSize = 12f
                maxLines = 1
                gravity = Gravity.CENTER
                setPadding(dp(14), dp(8), dp(14), dp(8))
                setOnClickListener {
                    selectedEffectIdx = idx
                    refreshEffectPills()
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
            val lpBtn = LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT,
                LinearLayout.LayoutParams.WRAP_CONTENT
            ).apply {
                marginEnd = dp(8)
            }
            effectBar.addView(pill, lpBtn)
            effectButtons.add(pill)
        }
        refreshEffectPills()

        val topLp = FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.MATCH_PARENT,
            FrameLayout.LayoutParams.WRAP_CONTENT,
            Gravity.TOP
        )
        root.addView(effectScroll, topLp)

        // Bottom FaceUnity-style compact beauty dock (single active slider + horizontal tabs)
        val bottomWrapper = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(12), dp(8), dp(12), dp(12))
        }
        val panel = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(16), dp(14), dp(16), dp(14))
            background = pillBg(0xAA10131C.toInt(), 0x33FFFFFF, radiusDp = 20)
        }

        val headerRow = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
        }
        val activeLabel = TextView(this).apply {
            setTextColor(0xFFFFFFFF.toInt())
            textSize = 13f
            layoutParams = LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f)
        }
        val resetBtn = TextView(this).apply {
            text = "Reset"
            textSize = 11f
            setTextColor(0xFFE2E8F0.toInt())
            background = pillBg(0x44FFFFFF, 0x33FFFFFF, radiusDp = 12)
            setPadding(dp(10), dp(4), dp(10), dp(4))
        }
        headerRow.addView(activeLabel)
        headerRow.addView(resetBtn)
        panel.addView(headerRow)

        val seekBar = SeekBar(this).apply {
            max = 100
            progressTintList = ColorStateList.valueOf(0xFF38BDF8.toInt())
            thumbTintList = ColorStateList.valueOf(0xFFFFFFFF.toInt())
            setPadding(dp(4), dp(10), dp(4), dp(10))
        }
        panel.addView(seekBar)

        val tabScroll = HorizontalScrollView(this).apply {
            isHorizontalScrollBarEnabled = false
            clipToPadding = false
        }
        val tabRow = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
        }
        tabScroll.addView(tabRow)
        panel.addView(tabScroll)

        data class BeautyTab(
            val shortName: String,
            val fullName: String,
            val getter: () -> Float,
            val setter: (Float) -> Unit
        )
        val tabs = listOf(
            BeautyTab("Smooth", "Skin Smooth", { smoothVal }, { smoothVal = it }),
            BeautyTab("Slim", "Face Slim", { slimVal }, { slimVal = it }),
            BeautyTab("Eyes", "Eye Enlarge", { eyeVal }, { eyeVal = it }),
            BeautyTab("Whiten", "Whiten", { whitenVal }, { whitenVal = it })
        )
        var selectedTabIdx = 0
        val tabViews = mutableListOf<TextView>()

        fun syncUiFromState() {
            val cur = tabs[selectedTabIdx]
            val pct = (cur.getter() * 100).toInt()
            activeLabel.text = "${cur.fullName}: $pct%"
            if (seekBar.progress != pct) {
                seekBar.progress = pct
            }
            tabViews.forEachIndexed { idx, tv ->
                val active = idx == selectedTabIdx
                val t = tabs[idx]
                val tPct = (t.getter() * 100).toInt()
                tv.text = "${t.shortName} $tPct%"
                tv.background = pillBg(
                    if (active) 0xFF38BDF8.toInt() else 0x33FFFFFF,
                    if (active) 0xFF7DD3FC.toInt() else 0x22FFFFFF,
                    radiusDp = 14
                )
                tv.setTextColor(if (active) 0xFF0B1120.toInt() else 0xFFFFFFFF.toInt())
            }
        }

        seekBar.setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
            override fun onProgressChanged(sb: SeekBar?, p: Int, fromUser: Boolean) {
                if (!fromUser) return
                tabs[selectedTabIdx].setter(p / 100f)
                syncUiFromState()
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

        resetBtn.setOnClickListener {
            smoothVal = 0f
            slimVal = 0f
            eyeVal = 0f
            whitenVal = 0f
            syncUiFromState()
            engine.setBeauty(0f, 0f, 0f, 0f)
        }

        tabs.forEachIndexed { idx, _ ->
            val tv = TextView(this).apply {
                textSize = 12f
                maxLines = 1
                gravity = Gravity.CENTER
                setPadding(dp(12), dp(7), dp(12), dp(7))
                setOnClickListener {
                    selectedTabIdx = idx
                    syncUiFromState()
                }
            }
            val lpTab = LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT,
                LinearLayout.LayoutParams.WRAP_CONTENT
            ).apply {
                marginEnd = dp(8)
            }
            tabRow.addView(tv, lpTab)
            tabViews.add(tv)
        }
        syncUiFromState()

        bottomWrapper.addView(panel)
        val lp = FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.MATCH_PARENT,
            FrameLayout.LayoutParams.WRAP_CONTENT,
            Gravity.BOTTOM
        )
        root.addView(bottomWrapper, lp)

        // Apply system bar / notch / gesture insets so buttons and sliders never clip
        root.setOnApplyWindowInsetsListener { _, insets ->
            val topInset: Int
            val bottomInset: Int
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                val sys = insets.getInsets(WindowInsets.Type.systemBars() or WindowInsets.Type.displayCutout())
                topInset = sys.top
                bottomInset = sys.bottom
            } else {
                @Suppress("DEPRECATION")
                topInset = insets.systemWindowInsetTop
                @Suppress("DEPRECATION")
                bottomInset = insets.systemWindowInsetBottom
            }
            effectScroll.setPadding(dp(12), topInset + dp(8), dp(12), dp(8))
            bottomWrapper.setPadding(dp(12), dp(8), dp(12), bottomInset + dp(10))
            insets
        }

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
                .setTargetAspectRatio(AspectRatio.RATIO_16_9)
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
                .setTargetAspectRatio(AspectRatio.RATIO_16_9)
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
                    .addOnSuccessListener { meshes ->
                        val mesh = meshes.firstOrNull()
                        if (mesh == null || mesh.allPoints.size < 468) {
                            engine.updateMesh(tsNs, 0f, null, 0, 0f, 0f)
                        } else {
                            val pts = mesh.allPoints
                            val buf = FloatArray(468 * 3)
                            for (i in 0 until 468) {
                                val p = pts[i].position
                                // Front camera preview is mirrored horizontally -> 1.0f - x
                                buf[i * 3] = 1.0f - (p.x / uprightW)
                                buf[i * 3 + 1] = p.y / uprightH
                                buf[i * 3 + 2] = p.z / uprightW
                            }
                            // Compute head roll (degrees) from mirrored left/right eye centers
                            val lx = (buf[33 * 3] + buf[133 * 3]) * 0.5f
                            val ly = (buf[33 * 3 + 1] + buf[133 * 3 + 1]) * 0.5f
                            val rx = (buf[362 * 3] + buf[263 * 3]) * 0.5f
                            val ry = (buf[362 * 3 + 1] + buf[263 * 3 + 1]) * 0.5f
                            val rollDeg = Math.toDegrees(atan2((ry - ly).toDouble(), (rx - lx).toDouble())).toFloat()

                            engine.updateMesh(tsNs, 0.96f, buf, 468, rollDeg, 0f)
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
