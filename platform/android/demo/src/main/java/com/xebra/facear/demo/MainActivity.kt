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
import android.view.MotionEvent
import android.view.Surface
import android.view.SurfaceHolder
import android.view.View
import android.view.WindowInsets
import android.widget.FrameLayout
import android.widget.HorizontalScrollView
import android.widget.LinearLayout
import android.widget.SeekBar
import android.widget.TextView
import android.widget.Toast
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
import com.xebra.facear.BeautyConfig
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
    private var whitenVal = 0.0f
    private var rosyVal = 0.0f
    private var acneVal = 0.0f
    private var clarityVal = 0.0f
    private var sharpenVal = 0.0f
    private var face3dVal = 0.0f
    private var brightEyeVal = 0.0f
    private var teethVal = 0.0f
    private var darkCircleVal = 0.0f
    private var wrinklesVal = 0.0f

    private var slimVal = 0.0f
    private var vFaceVal = 0.0f
    private var cheekboneVal = 0.0f
    private var eyeVal = 0.0f
    private var noseVal = 0.0f
    private var chinVal = 0.0f
    private var foreheadVal = 0.0f
    private var mouthSizeVal = 0.0f
    private var smileVal = 0.0f
    private var makeupOpacity = 0.75f
    private var activeMakeupPreset = 0 // 0=None, 1=Rose, 2=Glam
    private var activeLookIdx = 0 // 0=Default, 1=Look1, 2=Look2, 3=Look3
    private var masterBeautyOn = true
    private var isFrontCamera = true
    @Volatile private var isComparingOriginal = false

    private var activeEffect: EffectHandle? = null

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        glView = object : GLSurfaceView(this) {
            override fun surfaceDestroyed(holder: SurfaceHolder) {
                queueEvent {
                    screenBlit?.release()
                    screenBlit = null
                    engine.releaseGpu()
                    surfaceTexture?.setOnFrameAvailableListener(null)
                    surfaceTexture?.release()
                    surfaceTexture = null
                    if (oesTextureId != 0) {
                        GLES30.glDeleteTextures(1, intArrayOf(oesTextureId), 0)
                        oesTextureId = 0
                    }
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

        fun applyBeautyToEngine() {
            if (isComparingOriginal || !masterBeautyOn) {
                engine.setBeauty(BeautyConfig())
                glView.queueEvent {
                    activeEffect?.let { engine.setEffectParam(it, "opacity", 0f) }
                }
            } else {
                engine.setBeauty(
                    BeautyConfig(
                        skinSmooth = smoothVal,
                        faceSlim = slimVal,
                        eyeEnlarge = eyeVal,
                        noseSlim = noseVal,
                        chinLength = chinVal,
                        whiten = whitenVal,
                        rosy = rosyVal,
                        acne = acneVal,
                        clarity = clarityVal,
                        sharpen = sharpenVal,
                        face3d = face3dVal,
                        brightEye = brightEyeVal,
                        teethWhiten = teethVal,
                        darkCircle = darkCircleVal,
                        wrinkles = wrinklesVal,
                        vFace = vFaceVal,
                        cheekbone = cheekboneVal,
                        forehead = foreheadVal,
                        mouthSize = mouthSizeVal,
                        smile = smileVal
                    )
                )
                glView.queueEvent {
                    val op = if (activeMakeupPreset == 0) 0f else makeupOpacity
                    activeEffect?.let { engine.setEffectParam(it, "opacity", op) }
                }
            }
        }

        // Top utility bar (Flip Camera)
        val topBar = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.END or Gravity.CENTER_VERTICAL
            setPadding(dp(12), dp(12), dp(12), dp(8))
        }
        val flipBtn = TextView(this).apply {
            text = "Flip Camera"
            textSize = 12f
            setTextColor(0xFFFFFFFF.toInt())
            background = pillBg(0x88141822.toInt(), 0x44FFFFFF)
            setPadding(dp(14), dp(8), dp(14), dp(8))
            setOnClickListener {
                isFrontCamera = !isFrontCamera
                bindCamera()
            }
        }
        topBar.addView(flipBtn, LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.WRAP_CONTENT,
            LinearLayout.LayoutParams.WRAP_CONTENT
        ))

        val topLp = FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.MATCH_PARENT,
            FrameLayout.LayoutParams.WRAP_CONTENT,
            Gravity.TOP
        )
        root.addView(topBar, topLp)

        // Bottom FaceUnity-style Beauty Sheet
        val bottomWrapper = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(8), dp(4), dp(8), dp(10))
        }
        val panel = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(14), dp(12), dp(14), dp(12))
            background = pillBg(0xDD141318.toInt(), 0x26FFFFFF, radiusDp = 22)
        }

        // Sheet Header: Compare | On | Looks | Save
        val headerRow = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            setPadding(0, 0, 0, dp(8))
        }
        val compareBtn = TextView(this).apply {
            text = "Compare"
            textSize = 11f
            setTextColor(0xFFE2E8F0.toInt())
            background = pillBg(0x33FFFFFF, 0x22FFFFFF, radiusDp = 14)
            setPadding(dp(10), dp(5), dp(10), dp(5))
            setOnTouchListener { v, event ->
                when (event.actionMasked) {
                    MotionEvent.ACTION_DOWN -> {
                        isComparingOriginal = true
                        v.background = pillBg(0xFFEAB308.toInt(), 0xFFFACC15.toInt(), radiusDp = 14)
                        setTextColor(0xFF141318.toInt())
                        applyBeautyToEngine()
                        glView.requestRender()
                        true
                    }
                    MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                        isComparingOriginal = false
                        v.background = pillBg(0x33FFFFFF, 0x22FFFFFF, radiusDp = 14)
                        setTextColor(0xFFE2E8F0.toInt())
                        applyBeautyToEngine()
                        glView.requestRender()
                        true
                    }
                    else -> false
                }
            }
        }
        val onToggleBtn = TextView(this).apply {
            text = "On"
            textSize = 11f
            setPadding(dp(12), dp(5), dp(12), dp(5))
        }
        val sheetTitle = TextView(this).apply {
            text = "Looks"
            textSize = 14f
            gravity = Gravity.CENTER
            setTextColor(0xFFFFFFFF.toInt())
            layoutParams = LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f)
        }
        val saveBtn = TextView(this).apply {
            text = "Save"
            textSize = 12f
            setTextColor(0xFFFACC15.toInt())
            setPadding(dp(10), dp(5), dp(6), dp(5))
        }
        headerRow.addView(compareBtn, LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.WRAP_CONTENT,
            LinearLayout.LayoutParams.WRAP_CONTENT
        ).apply { marginEnd = dp(6) })
        headerRow.addView(onToggleBtn)
        headerRow.addView(sheetTitle)
        headerRow.addView(saveBtn)
        panel.addView(headerRow)

        // Looks Preset Row (Default, Look 1, Look 2, Look 3)
        val looksRow = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            setPadding(0, 0, 0, dp(8))
        }
        panel.addView(looksRow)

        // Active Tool Label + SeekBar
        val activeLabel = TextView(this).apply {
            setTextColor(0xFFE2E8F0.toInt())
            textSize = 12f
            setPadding(dp(4), 0, dp(4), 0)
        }
        panel.addView(activeLabel)

        val seekBar = SeekBar(this).apply {
            max = 100
            progressTintList = ColorStateList.valueOf(0xFFEAB308.toInt())
            thumbTintList = ColorStateList.valueOf(0xFFFFFFFF.toInt())
            setPadding(dp(4), dp(6), dp(4), dp(8))
        }
        panel.addView(seekBar)

        // Circular Tool Strip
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

        // Bottom Category Tabs (Beauty | Reshape | Makeup)
        val categoryRow = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            setPadding(0, dp(10), 0, dp(2))
        }
        panel.addView(categoryRow)

        data class ParamTab(
            val category: Int, // 0=Beauty, 1=Reshape, 2=Makeup
            val shortName: String,
            val fullName: String,
            val badge: String,
            val bidirectional: Boolean = false,
            val isReset: Boolean = false,
            val getter: () -> Float,
            val setter: (Float) -> Unit
        )

        fun loadMakeupPreset(presetIdx: Int) {
            activeMakeupPreset = presetIdx
            val json = when (presetIdx) {
                1 -> """{"version":1,"name":"Rose Makeup","nodes":[{"id":"m1","type":"makeup","anchor":"mouth","opacity":$makeupOpacity,"color":"#D9536F","enabled":true}],"triggers":[]}"""
                2 -> """{"version":1,"name":"Glam Makeup","nodes":[{"id":"m1","type":"makeup","anchor":"mouth","opacity":$makeupOpacity,"color":"#B81D3A","enabled":true}],"triggers":[]}"""
                else -> null
            }
            glView.queueEvent {
                activeEffect?.let { engine.unloadEffect(it) }
                activeEffect = null
                if (json != null) {
                    val f = File(cacheDir, "makeup_preset_$presetIdx.far")
                    f.writeText(json)
                    activeEffect = engine.loadEffect(f.absolutePath)
                }
            }
        }

        fun applyLookPreset(idx: Int) {
            activeLookIdx = idx
            clarityVal = 0f; sharpenVal = 0f; face3dVal = 0f
            brightEyeVal = 0f; teethVal = 0f; darkCircleVal = 0f; wrinklesVal = 0f
            when (idx) {
                0 -> { smoothVal = 0.55f; acneVal = 0f; whitenVal = 0f; rosyVal = 0f }
                1 -> { smoothVal = 0.60f; acneVal = 0.35f; whitenVal = 0.35f; rosyVal = 0.30f }
                2 -> { smoothVal = 0.72f; acneVal = 0.50f; whitenVal = 0.50f; rosyVal = 0.40f }
                3 -> { smoothVal = 0.85f; acneVal = 0.60f; whitenVal = 0.65f; rosyVal = 0.50f }
            }
        }

        val prefs = getSharedPreferences("xebra_beauty_prefs_v2", MODE_PRIVATE)
        if (prefs.getBoolean("saved", false)) {
            smoothVal = prefs.getFloat("smooth", 0.55f)
            acneVal = prefs.getFloat("acne", 0f)
            whitenVal = prefs.getFloat("whiten", 0f)
            rosyVal = prefs.getFloat("rosy", 0f)
            clarityVal = prefs.getFloat("clarity", 0f)
            sharpenVal = prefs.getFloat("sharpen", 0f)
            face3dVal = prefs.getFloat("face3d", 0f)
            brightEyeVal = prefs.getFloat("brightEye", 0f)
            teethVal = prefs.getFloat("teeth", 0f)
            darkCircleVal = prefs.getFloat("darkCircle", 0f)
            wrinklesVal = prefs.getFloat("wrinkles", 0f)
            slimVal = prefs.getFloat("slim", 0f)
            vFaceVal = prefs.getFloat("vFace", 0f)
            cheekboneVal = prefs.getFloat("cheekbone", 0f)
            eyeVal = prefs.getFloat("eye", 0f)
            noseVal = prefs.getFloat("nose", 0f)
            chinVal = prefs.getFloat("chin", 0f)
            foreheadVal = prefs.getFloat("forehead", 0f)
            mouthSizeVal = prefs.getFloat("mouthSize", 0f)
            smileVal = prefs.getFloat("smile", 0f)
        } else {
            applyLookPreset(0)
        }

        val allTabs = listOf(
            ParamTab(0, "Recover", "Recover Beauty", "↺", false, true, { 0f }, {}),
            ParamTab(0, "Fine", "Fine Smooth", "✦", false, false, { smoothVal }, { smoothVal = it }),
            ParamTab(0, "Acne", "Acne / Pore", "◌", false, false, { acneVal }, { acneVal = it }),
            ParamTab(0, "Whiten", "Whiten", "☀", false, false, { whitenVal }, { whitenVal = it }),
            ParamTab(0, "Rosy", "Rosy", "✿", false, false, { rosyVal }, { rosyVal = it }),
            ParamTab(0, "Clarity", "Clarity", "◈", false, false, { clarityVal }, { clarityVal = it }),
            ParamTab(0, "Sharpen", "Sharpen", "△", false, false, { sharpenVal }, { sharpenVal = it }),
            ParamTab(0, "Face", "3D Face Light", "◐", false, false, { face3dVal }, { face3dVal = it }),
            ParamTab(0, "Bright Eye", "Bright Eye", "◉", false, false, { brightEyeVal }, { brightEyeVal = it }),
            ParamTab(0, "Teeth", "Teeth Whiten", "◡", false, false, { teethVal }, { teethVal = it }),
            ParamTab(0, "Dark Circle", "Dark Circle", "◠", false, false, { darkCircleVal }, { darkCircleVal = it }),
            ParamTab(0, "Wrinkles", "Wrinkles", "≈", false, false, { wrinklesVal }, { wrinklesVal = it }),

            ParamTab(1, "Recover", "Recover Reshape", "↺", false, true, { 0f }, {}),
            ParamTab(1, "Slim", "Face Slim", "◇", false, false, { slimVal }, { slimVal = it }),
            ParamTab(1, "V-Face", "V-Face", "▽", false, false, { vFaceVal }, { vFaceVal = it }),
            ParamTab(1, "Cheek", "Cheekbone", "◈", false, false, { cheekboneVal }, { cheekboneVal = it }),
            ParamTab(1, "Eyes", "Eye Enlarge", "◉", false, false, { eyeVal }, { eyeVal = it }),
            ParamTab(1, "Nose", "Nose Slim", "△", false, false, { noseVal }, { noseVal = it }),
            ParamTab(1, "Chin", "Chin Length", "◡", true, false, { chinVal }, { chinVal = it }),
            ParamTab(1, "Forehead", "Forehead", "◠", true, false, { foreheadVal }, { foreheadVal = it }),
            ParamTab(1, "Mouth", "Mouth Size", "○", true, false, { mouthSizeVal }, { mouthSizeVal = it }),
            ParamTab(1, "Smile", "Smile", "☺", false, false, { smileVal }, { smileVal = it }),

            ParamTab(2, "Off", "Makeup Off", "✕", false, false, { 0f }, { loadMakeupPreset(0) }),
            ParamTab(2, "Rose", "Rose Makeup", "❀", false, false, { if (activeMakeupPreset == 1) makeupOpacity else 0f }, {
                makeupOpacity = it
                if (activeMakeupPreset != 1) loadMakeupPreset(1)
            }),
            ParamTab(2, "Glam", "Studio Glam", "★", false, false, { if (activeMakeupPreset == 2) makeupOpacity else 0f }, {
                makeupOpacity = it
                if (activeMakeupPreset != 2) loadMakeupPreset(2)
            })
        )

        var selectedCategory = 0
        var selectedTab: ParamTab = allTabs[1] // Fine
        val categoryNames = listOf("Beauty", "Reshape", "Makeup")
        val categoryViews = mutableListOf<TextView>()
        val lookNames = listOf("Default", "Look 1", "Look 2", "Look 3")
        val lookViews = mutableListOf<TextView>()

        data class ToolHolder(
            val container: LinearLayout,
            val circle: TextView,
            val label: TextView
        )
        val tabViews = mutableMapOf<ParamTab, ToolHolder>()

        fun syncUiFromState() {
            onToggleBtn.text = if (masterBeautyOn) "On" else "Off"
            onToggleBtn.background = pillBg(
                if (masterBeautyOn) 0xFFEAB308.toInt() else 0x33FFFFFF,
                if (masterBeautyOn) 0xFFFACC15.toInt() else 0x22FFFFFF,
                radiusDp = 14
            )
            onToggleBtn.setTextColor(if (masterBeautyOn) 0xFF141318.toInt() else 0xFFE2E8F0.toInt())

            looksRow.visibility = if (selectedCategory == 0) View.VISIBLE else View.GONE
            sheetTitle.text = categoryNames[selectedCategory]
            lookViews.forEachIndexed { idx, tv ->
                val active = idx == activeLookIdx
                tv.background = pillBg(
                    if (active) 0x33EAB308 else 0x22FFFFFF,
                    if (active) 0xFFFACC15.toInt() else 0x22FFFFFF,
                    radiusDp = 16
                )
                tv.setTextColor(if (active) 0xFFFACC15.toInt() else 0xFFE2E8F0.toInt())
            }

            val v = selectedTab.getter()
            val pct = (v * 100).toInt()
            activeLabel.text = "${selectedTab.fullName}: $pct%"
            if (selectedTab.bidirectional) {
                seekBar.max = 200
                val target = (pct + 100).coerceIn(0, 200)
                if (seekBar.progress != target) seekBar.progress = target
            } else {
                seekBar.max = 100
                val target = pct.coerceIn(0, 100)
                if (seekBar.progress != target) seekBar.progress = target
            }
            seekBar.isEnabled = !selectedTab.isReset && !(selectedTab.category == 2 && selectedTab.shortName == "Off")

            categoryViews.forEachIndexed { idx, tv ->
                val active = idx == selectedCategory
                tv.setTextColor(if (active) 0xFFFACC15.toInt() else 0xFF94A3B8.toInt())
            }
            tabViews.forEach { (tab, holder) ->
                val visible = tab.category == selectedCategory
                holder.container.visibility = if (visible) View.VISIBLE else View.GONE
                val active = if (tab.category == 2) {
                    (tab.shortName == "Off" && activeMakeupPreset == 0) ||
                    (tab.shortName == "Rose" && activeMakeupPreset == 1) ||
                    (tab.shortName == "Glam" && activeMakeupPreset == 2)
                } else {
                    tab == selectedTab
                }
                val hasValue = !tab.isReset && kotlin.math.abs(tab.getter()) > 0.01f
                holder.circle.background = pillBg(
                    if (active) 0xFFEAB308.toInt() else 0x26FFFFFF,
                    if (active) 0xFFFACC15.toInt() else if (hasValue) 0xFF38BDF8.toInt() else 0x22FFFFFF,
                    radiusDp = 22
                )
                holder.circle.setTextColor(if (active) 0xFF141318.toInt() else 0xFFFFFFFF.toInt())
                holder.label.setTextColor(if (active) 0xFFFACC15.toInt() else 0xFFE2E8F0.toInt())
            }
        }

        onToggleBtn.setOnClickListener {
            masterBeautyOn = !masterBeautyOn
            syncUiFromState()
            applyBeautyToEngine()
        }

        saveBtn.setOnClickListener {
            prefs.edit()
                .putBoolean("saved", true)
                .putFloat("smooth", smoothVal)
                .putFloat("acne", acneVal)
                .putFloat("whiten", whitenVal)
                .putFloat("rosy", rosyVal)
                .putFloat("clarity", clarityVal)
                .putFloat("sharpen", sharpenVal)
                .putFloat("face3d", face3dVal)
                .putFloat("brightEye", brightEyeVal)
                .putFloat("teeth", teethVal)
                .putFloat("darkCircle", darkCircleVal)
                .putFloat("wrinkles", wrinklesVal)
                .putFloat("slim", slimVal)
                .putFloat("vFace", vFaceVal)
                .putFloat("cheekbone", cheekboneVal)
                .putFloat("eye", eyeVal)
                .putFloat("nose", noseVal)
                .putFloat("chin", chinVal)
                .putFloat("forehead", foreheadVal)
                .putFloat("mouthSize", mouthSizeVal)
                .putFloat("smile", smileVal)
                .apply()
            Toast.makeText(this, "Beauty preset saved", Toast.LENGTH_SHORT).show()
        }

        lookNames.forEachIndexed { idx, name ->
            val tv = TextView(this).apply {
                text = name
                textSize = 11f
                gravity = Gravity.CENTER
                setPadding(dp(12), dp(6), dp(12), dp(6))
                setOnClickListener {
                    applyLookPreset(idx)
                    syncUiFromState()
                    applyBeautyToEngine()
                }
            }
            looksRow.addView(tv, LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT,
                LinearLayout.LayoutParams.WRAP_CONTENT
            ).apply { marginEnd = dp(8) })
            lookViews.add(tv)
        }

        seekBar.setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
            override fun onProgressChanged(sb: SeekBar?, p: Int, fromUser: Boolean) {
                if (!fromUser) return
                val value = if (selectedTab.bidirectional) (p - 100) / 100f else p / 100f
                selectedTab.setter(value)
                syncUiFromState()
                applyBeautyToEngine()
            }
            override fun onStartTrackingTouch(sb: SeekBar?) {}
            override fun onStopTrackingTouch(sb: SeekBar?) {}
        })

        categoryNames.forEachIndexed { idx, name ->
            val tv = TextView(this).apply {
                text = name
                textSize = 13f
                gravity = Gravity.CENTER
                setPadding(dp(12), dp(4), dp(16), dp(4))
                setOnClickListener {
                    selectedCategory = idx
                    selectedTab = allTabs.first { it.category == idx && !it.isReset }
                    syncUiFromState()
                }
            }
            categoryRow.addView(tv)
            categoryViews.add(tv)
        }

        allTabs.forEach { tab ->
            val col = LinearLayout(this).apply {
                orientation = LinearLayout.VERTICAL
                gravity = Gravity.CENTER_HORIZONTAL
                setPadding(dp(6), dp(2), dp(6), dp(2))
            }
            val circle = TextView(this).apply {
                text = tab.badge
                textSize = 16f
                gravity = Gravity.CENTER
                layoutParams = LinearLayout.LayoutParams(dp(44), dp(44))
            }
            val lbl = TextView(this).apply {
                text = tab.shortName
                textSize = 10f
                maxLines = 1
                gravity = Gravity.CENTER
                setPadding(0, dp(4), 0, 0)
            }
            col.addView(circle)
            col.addView(lbl)
            col.setOnClickListener {
                if (tab.isReset) {
                    if (tab.category == 0) {
                        smoothVal = 0f; acneVal = 0f; whitenVal = 0f; rosyVal = 0f
                        clarityVal = 0f; sharpenVal = 0f; face3dVal = 0f
                        brightEyeVal = 0f; teethVal = 0f; darkCircleVal = 0f; wrinklesVal = 0f
                    } else if (tab.category == 1) {
                        slimVal = 0f; vFaceVal = 0f; cheekboneVal = 0f; eyeVal = 0f
                        noseVal = 0f; chinVal = 0f; foreheadVal = 0f; mouthSizeVal = 0f; smileVal = 0f
                    }
                } else {
                    selectedTab = tab
                    if (tab.category == 2) {
                        when (tab.shortName) {
                            "Off" -> loadMakeupPreset(0)
                            "Rose" -> loadMakeupPreset(1)
                            "Glam" -> loadMakeupPreset(2)
                        }
                    }
                }
                syncUiFromState()
                applyBeautyToEngine()
            }
            tabRow.addView(col, LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT,
                LinearLayout.LayoutParams.WRAP_CONTENT
            ).apply { marginEnd = dp(4) })
            tabViews[tab] = ToolHolder(col, circle, lbl)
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
            topBar.setPadding(dp(12), topInset + dp(8), dp(12), dp(8))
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
                                val nx = p.x / uprightW
                                // Front camera preview is mirrored horizontally -> 1.0f - x
                                buf[i * 3] = if (isFrontCamera) 1.0f - nx else nx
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

            val selector = if (isFrontCamera) {
                CameraSelector.DEFAULT_FRONT_CAMERA
            } else {
                CameraSelector.DEFAULT_BACK_CAMERA
            }
            provider.unbindAll()
            provider.bindToLifecycle(this, selector, preview, analysis)
        }, ContextCompat.getMainExecutor(this))
    }

    override fun onResume() {
        super.onResume()
        glView.onResume()
        if (surfaceTexture != null) {
            startCameraIfPermitted()
        }
    }

    override fun onPause() {
        super.onPause()
        val providerFuture = ProcessCameraProvider.getInstance(this)
        providerFuture.addListener({
            runCatching { providerFuture.get().unbindAll() }
        }, ContextCompat.getMainExecutor(this))
        glView.onPause()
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
