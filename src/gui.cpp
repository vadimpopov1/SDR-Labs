#include "../headers/gui.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstring>
#include <mutex>
#include <vector>

#define GL_SILENCE_DEPRECATION
#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "implot.h"

namespace {
std::mutex g_mutex;
std::vector<float> g_i;
std::vector<float> g_q;
std::vector<float> g_mag;
std::vector<float> g_x;
uint64_t g_frame_id = 0;

constexpr int FFT_SIZE = 1024;
constexpr int WATERFALL_ROWS = 150;
constexpr float PI = 3.14159265358979323846f;

void compute_fft(std::vector<std::complex<float>>& a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; i++) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        float ang = -2.0f * PI / static_cast<float>(len);
        std::complex<float> wlen(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            std::complex<float> w(1.0f, 0.0f);
            for (size_t j = 0; j < len / 2; j++) {
                std::complex<float> u = a[i + j];
                std::complex<float> v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wlen;
            }
        }
    }
}

void apply_modern_dark_theme() {
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 0.0f;
    style.ChildRounding = 6.0f;
    style.FrameRounding = 4.0f;
    style.GrabRounding = 4.0f;
    style.PopupRounding = 4.0f;
    style.ScrollbarRounding = 4.0f;
    style.FramePadding = ImVec2(8, 5);
    style.ItemSpacing = ImVec2(10, 8);
    style.WindowPadding = ImVec2(12, 12);

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_WindowBg] = ImVec4(0.07f, 0.08f, 0.10f, 1.00f);
    colors[ImGuiCol_ChildBg] = ImVec4(0.10f, 0.11f, 0.14f, 1.00f);
    colors[ImGuiCol_Border] = ImVec4(0.20f, 0.24f, 0.30f, 0.60f);
    colors[ImGuiCol_FrameBg] = ImVec4(0.14f, 0.16f, 0.20f, 1.00f);
    colors[ImGuiCol_FrameBgHovered] = ImVec4(0.19f, 0.22f, 0.28f, 1.00f);
    colors[ImGuiCol_FrameBgActive] = ImVec4(0.24f, 0.28f, 0.35f, 1.00f);
    colors[ImGuiCol_CheckMark] = ImVec4(0.00f, 0.78f, 0.90f, 1.00f);
    colors[ImGuiCol_SliderGrab] = ImVec4(0.00f, 0.70f, 0.85f, 1.00f);
    colors[ImGuiCol_SliderGrabActive] = ImVec4(0.15f, 0.85f, 1.00f, 1.00f);
    colors[ImGuiCol_Button] = ImVec4(0.16f, 0.20f, 0.26f, 1.00f);
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.22f, 0.28f, 0.36f, 1.00f);
    colors[ImGuiCol_ButtonActive] = ImVec4(0.00f, 0.65f, 0.80f, 1.00f);
    colors[ImGuiCol_Text] = ImVec4(0.90f, 0.93f, 0.96f, 1.00f);
    colors[ImGuiCol_TextDisabled] = ImVec4(0.45f, 0.50f, 0.58f, 1.00f);

    ImPlotStyle& pstyle = ImPlot::GetStyle();
    pstyle.PlotPadding = ImVec2(8, 8);
    pstyle.LabelPadding = ImVec2(4, 4);
    pstyle.Colors[ImPlotCol_PlotBg] = ImVec4(0.06f, 0.07f, 0.09f, 1.00f);
    pstyle.Colors[ImPlotCol_FrameBg] = ImVec4(0.09f, 0.10f, 0.13f, 1.00f);
    pstyle.Colors[ImPlotCol_PlotBorder] = ImVec4(0.22f, 0.26f, 0.33f, 0.80f);
}
}

void gui_push_samples(const int16_t* iq_interleaved, size_t num_complex_samples) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_i.resize(num_complex_samples);
    g_q.resize(num_complex_samples);
    g_mag.resize(num_complex_samples);
    g_x.resize(num_complex_samples);

    for (size_t k = 0; k < num_complex_samples; k++) {
        float i_val = static_cast<float>(iq_interleaved[2 * k]);
        float q_val = static_cast<float>(iq_interleaved[2 * k + 1]);
        g_i[k] = i_val;
        g_q[k] = q_val;
        g_mag[k] = std::sqrt(i_val * i_val + q_val * q_val);
        g_x[k] = static_cast<float>(k);
    }
    g_frame_id++;
}

void gui_run_loop(std::atomic<bool>& running) {
    if (!glfwInit()) {
        running = false;
        return;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);

    GLFWwindow* window = glfwCreateWindow(1500, 900, "PlutoSDR Real-Time Signal Analyzer", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        running = false;
        return;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();
    apply_modern_dark_theme();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 150");

    std::vector<float> loc_i, loc_q, loc_mag, loc_x;
    std::vector<float> qpsk_i, qpsk_q;

    std::vector<float> waterfall_data(WATERFALL_ROWS * FFT_SIZE, -100.0f);
    std::vector<float> current_spectrum(FFT_SIZE, -100.0f);
    std::vector<float> freq_bins(FFT_SIZE);
    std::vector<float> hann_window(FFT_SIZE);
    std::vector<std::complex<float>> fft_buf(FFT_SIZE);

    for (int i = 0; i < FFT_SIZE; i++) {
        freq_bins[i] = static_cast<float>(i - FFT_SIZE / 2) / static_cast<float>(FFT_SIZE);
        hann_window[i] = 0.5f * (1.0f - std::cos(2.0f * PI * i / (FFT_SIZE - 1)));
    }

    int offset = 0;
    const int decimation = 10;
    bool pause = false;
    bool show_i = true, show_q = true, show_mag = true;
    float db_min = -90.0f;
    float db_max = 10.0f;
    uint64_t last_processed_frame = 0;

    while (!glfwWindowShouldClose(window) && running.load()) {
        glfwPollEvents();

        uint64_t current_frame = 0;
        if (!pause) {
            std::lock_guard<std::mutex> lock(g_mutex);
            loc_i = g_i;
            loc_q = g_q;
            loc_mag = g_mag;
            loc_x = g_x;
            current_frame = g_frame_id;
        }

        qpsk_i.clear();
        qpsk_q.clear();
        for (size_t k = static_cast<size_t>(offset); k < loc_i.size(); k += decimation) {
            qpsk_i.push_back(loc_i[k]);
            qpsk_q.push_back(loc_q[k]);
        }

        if (!pause && current_frame != last_processed_frame && loc_i.size() >= FFT_SIZE) {
            last_processed_frame = current_frame;

            for (int i = 0; i < FFT_SIZE; i++) {
                float norm_i = (loc_i[i] / 32768.0f) * hann_window[i];
                float norm_q = (loc_q[i] / 32768.0f) * hann_window[i];
                fft_buf[i] = std::complex<float>(norm_i, norm_q);
            }

            compute_fft(fft_buf);

            for (int i = 0; i < FFT_SIZE; i++) {
                int shifted_idx = (i + FFT_SIZE / 2) % FFT_SIZE;
                float mag = std::abs(fft_buf[shifted_idx]) / (FFT_SIZE * 0.5f);
                current_spectrum[i] = 20.0f * std::log10(mag + 1e-7f);
            }

            std::memmove(waterfall_data.data() + FFT_SIZE,
                         waterfall_data.data(),
                         (WATERFALL_ROWS - 1) * FFT_SIZE * sizeof(float));
            std::memcpy(waterfall_data.data(),
                        current_spectrum.data(),
                        FFT_SIZE * sizeof(float));
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);
        ImGui::Begin("SDR Monitor", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize);

        ImGui::BeginChild("ControlBar", ImVec2(0, 44), true, ImGuiWindowFlags_NoScrollbar);
        
        if (pause) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.25f, 0.25f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.95f, 0.35f, 0.35f, 1.0f));
            if (ImGui::Button("PAUSED (Resume)", ImVec2(140, 26))) pause = false;
            ImGui::PopStyleColor(2);
        } else {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.10f, 0.55f, 0.35f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.15f, 0.65f, 0.42f, 1.0f));
            if (ImGui::Button("LIVE (Freeze)", ImVec2(140, 26))) pause = true;
            ImGui::PopStyleColor(2);
        }

        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();

        ImGui::SetNextItemWidth(160);
        ImGui::SliderInt("Symbol Offset", &offset, 0, decimation - 1);

        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();

        ImGui::Checkbox("I (In-Phase)", &show_i);
        ImGui::SameLine();
        ImGui::Checkbox("Q (Quadrature)", &show_q);
        ImGui::SameLine();
        ImGui::Checkbox("|Z| Magnitude", &show_mag);

        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();

        ImGui::SetNextItemWidth(110);
        ImGui::DragFloat("Min dB", &db_min, 1.0f, -140.0f, db_max - 5.0f, "%.0f dB");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(110);
        ImGui::DragFloat("Max dB", &db_max, 1.0f, db_min + 5.0f, 40.0f, "%.0f dB");

        ImGui::SameLine();
        if (ImGui::Button("Clear Waterfall")) {
            std::fill(waterfall_data.begin(), waterfall_data.end(), -120.0f);
        }

        ImGui::EndChild();

        float avail_w = ImGui::GetContentRegionAvail().x;
        float avail_h = ImGui::GetContentRegionAvail().y;
        float left_col_w = avail_w * 0.64f;
        float top_row_h = avail_h * 0.48f;

        ImGui::BeginGroup();
        
        if (ImPlot::BeginPlot("Time Domain Waveform", ImVec2(left_col_w, top_row_h))) {
            ImPlot::SetupAxes("Sample Index", "Amplitude (ADC)");
            ImPlot::SetupAxisLimits(ImAxis_Y1, -35000, 35000, ImGuiCond_Once);

            if (!loc_x.empty()) {
                if (show_i) {
                    ImPlot::SetNextLineStyle(ImVec4(0.15f, 0.60f, 1.00f, 1.0f), 1.2f);
                    ImPlot::PlotLine("I (Real)", loc_x.data(), loc_i.data(), static_cast<int>(loc_x.size()));
                }
                if (show_q) {
                    ImPlot::SetNextLineStyle(ImVec4(1.00f, 0.30f, 0.35f, 1.0f), 1.2f);
                    ImPlot::PlotLine("Q (Imag)", loc_x.data(), loc_q.data(), static_cast<int>(loc_x.size()));
                }
                if (show_mag) {
                    ImPlot::SetNextLineStyle(ImVec4(0.10f, 0.85f, 0.45f, 0.85f), 1.2f);
                    ImPlot::PlotLine("|Z| (Mag)", loc_x.data(), loc_mag.data(), static_cast<int>(loc_x.size()));
                }
            }
            ImPlot::EndPlot();
        }

        ImPlot::PushColormap(ImPlotColormap_Viridis);
        if (ImPlot::BeginPlot("Waterfall Spectrogram (dBFS)", ImVec2(left_col_w, -1))) {
            ImPlot::SetupAxes("Normalized Frequency (f / Fs)", "History (Frames)",
                              ImPlotAxisFlags_NoGridLines, ImPlotAxisFlags_NoGridLines);
            ImPlot::SetupAxisLimits(ImAxis_X1, -0.5, 0.5, ImGuiCond_Always);
            ImPlot::SetupAxisLimits(ImAxis_Y1, 0, WATERFALL_ROWS, ImGuiCond_Always);

            ImPlot::PlotHeatmap("##WaterfallHeatmap",
                                waterfall_data.data(),
                                WATERFALL_ROWS,
                                FFT_SIZE,
                                db_min,
                                db_max,
                                nullptr,
                                ImPlotPoint(-0.5, WATERFALL_ROWS),
                                ImPlotPoint(0.5, 0));
            ImPlot::EndPlot();
        }
        ImPlot::PopColormap();

        ImGui::EndGroup();

        ImGui::SameLine();

        ImGui::BeginGroup();

        if (ImPlot::BeginPlot("QPSK Constellation", ImVec2(-1, top_row_h), ImPlotFlags_Equal)) {
            ImPlot::SetupAxes("In-Phase (I)", "Quadrature (Q)");
            ImPlot::SetupAxisLimits(ImAxis_X1, -35000, 35000, ImGuiCond_Once);
            ImPlot::SetupAxisLimits(ImAxis_Y1, -35000, 35000, ImGuiCond_Once);

            if (!qpsk_i.empty()) {
                ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 3.5f, ImVec4(0.00f, 0.85f, 0.95f, 0.75f));
                ImPlot::PlotScatter("Symbols", qpsk_i.data(), qpsk_q.data(), static_cast<int>(qpsk_i.size()));
            }
            ImPlot::EndPlot();
        }

        if (ImPlot::BeginPlot("Power Spectral Density (FFT)", ImVec2(-1, -1))) {
            ImPlot::SetupAxes("Normalized Frequency (f / Fs)", "Power (dBFS)");
            ImPlot::SetupAxisLimits(ImAxis_X1, -0.5, 0.5, ImGuiCond_Always);
            ImPlot::SetupAxisLimits(ImAxis_Y1, db_min, db_max, ImGuiCond_Always);

            ImPlot::SetNextLineStyle(ImVec4(1.00f, 0.75f, 0.15f, 1.0f), 1.3f);
            ImPlot::SetNextFillStyle(ImVec4(1.00f, 0.75f, 0.15f, 0.18f));
            ImPlot::PlotShaded("PSD", freq_bins.data(), current_spectrum.data(), FFT_SIZE, db_min);
            ImPlot::PlotLine("PSD", freq_bins.data(), current_spectrum.data(), FFT_SIZE);

            ImPlot::EndPlot();
        }

        ImGui::EndGroup();

        ImGui::End();

        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.07f, 0.08f, 0.10f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }

    running = false;

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
}