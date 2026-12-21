#include "graphics/ogl/opengl.hpp"
#include <glm/fwd.hpp>
#include <string>
#include "default_shaders.hpp"
#include "graphics/camera.hpp"
#include "graphics/debug.hpp"
#include "graphics/frustum.hpp"
#include "graphics/ogl/gl_terrain_renderer.hpp"
#include "graphics/ogl/gl_texture_loader.hpp"
#include "graphics/outline_renderer.hpp"
#include "graphics/skybox.hpp"
#include "graphics/terrain_renderer.hpp"
#include "graphics/texture_loader.hpp"
#include "project_file/project_file.hpp"
#include "settings/graphics.hpp"
#include "terrain/map.hpp"

#define GLM_ENABLE_EXPERIMENTAL
#include <GL/glew.h>
#include <GL/gl.h>
#include <GLFW/glfw3.h>
#include <RaphEngine2/export.hpp>
#include <RaphEngine2/logger/logger.hpp>
#include <RaphEngine2/renderable.hpp>
#include <RaphEngine2/settings/settings.hpp>
#include <RaphEngine2/graphics/ogl/gl_mesh_renderer.hpp>
#include <RaphEngine2/graphics/ogl/gl_shadow_renderer.hpp>
#include "objects/mesh.hpp"
#include "utils.hpp"
#include "inputs/rmlui_input.hpp"

#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

namespace raphEngine::graphics::ogl
{

    void framebuffer_size_callback(GLFWwindow* window, int width, int height)
    {
        (void)window;
        glViewport(0, 0, width, height);
        GraphicApi::viewport_res_x = width;
        GraphicApi::viewport_res_y = height;

        if (Core::is_editor_mode_on())
        {
            GraphicApi::window_res_x = width;
            GraphicApi::window_res_y = height;
        }
        else if (RmlUiRenderer::instance_)
        {
            RmlUiRenderer::instance_->Resize(width, height);
        }
    }

    GLFWwindow* window;

    double scroll_offset = 0.0;
    GLFWscrollfun previous_scroll_callback = nullptr;

    void SetHints()
    {
#ifdef __ANDROID__
        glfwWindowHint(GLFW_CONTEXT_CREATION_API, GLFW_EGL_CONTEXT_API);
#endif
        glfwWindowHint(GLFW_SAMPLES, 1);
        glfwWindowHint(GLFW_MAXIMIZED, GLFW_TRUE);

        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
        glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, true);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    }

    void OpenGL::ShowStartupScreen() const
    {
        TextureLoader::RawTexture StartupImage =
            TextureLoader::getInstance()->load_texture_raw(
                Project::startup_screen_path);
        unsigned int textureId =
            GL_TextureLoader::upload_to_gl(StartupImage, true);
        if (textureId == 0)
            return;

        auto shader = GlShader::create_shader(startup_screen_vs_shader,
                                              startup_screen_fs_shader);

        int fbWidth = 0, fbHeight = 0;
        glfwGetFramebufferSize(window, &fbWidth, &fbHeight);

        float windowAspect =
            fbHeight > 0 ? float(fbWidth) / float(fbHeight) : 1.0f;
        float imageAspect = StartupImage.height > 0
            ? float(StartupImage.width) / float(StartupImage.height)
            : 1.0f;

        float scaleX = 1.0f, scaleY = 1.0f;
        if (imageAspect > windowAspect)
            scaleX = imageAspect / windowAspect;
        else
            scaleY = windowAspect / imageAspect;

        float x0 = -scaleX, x1 = scaleX, y0 = -scaleY, y1 = scaleY;

        float vertices[] = {
            x0, y0, 0.0f, 1.0f, x1, y0, 1.0f, 1.0f, x1, y1, 1.0f, 0.0f,

            x0, y0, 0.0f, 1.0f, x1, y1, 1.0f, 0.0f, x0, y1, 0.0f, 0.0f,
        };

        unsigned int vao = 0, vbo = 0;
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices,
                     GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                              (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                              (void*)(2 * sizeof(float)));

        glViewport(0, 0, fbWidth, fbHeight);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_BLEND);
        glDisable(GL_SCISSOR_TEST);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        shader->use();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, textureId);
        shader->setValue("uTex", 0);
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        glfwSwapBuffers(window);

        glBindVertexArray(0);
        glDeleteVertexArrays(1, &vao);
        glDeleteBuffers(1, &vbo);
        glDeleteTextures(1, &textureId);
    }

    void OpenGL::Init(const std::string& window_name)
    {
        if (!glfwInit())
        {
            Logger::LogError("Failed to initialize GLFW");
            exit(EXIT_FAILURE);
        }

        SetHints();
        instance_ = this;

        GLFWmonitor* monitor = glfwGetPrimaryMonitor();

        auto& gfx = Settings::Get<GraphicsSettings>();

        auto [ResX, ResY] = gfx.getResolution();
        viewport_res_x = ResX;
        viewport_res_y = ResY;

        window = glfwCreateWindow(ResX, ResY, window_name.c_str(),
                                  gfx.fullscreen ? monitor : NULL, NULL);

        if (!window)
        {
            Logger::LogError("Failed to create window (skill issue)");
            const char* description;
            int code = glfwGetError(&description);

            Logger::LogError("Error code: ", code,
                             ", description: ", description);
            glfwTerminate();
            exit(EXIT_FAILURE);
        }

        previous_scroll_callback =
            glfwSetScrollCallback(window, ScrollCallback);

        int x, y;
        glfwGetWindowSize(window, &x, &y);
        viewport_res_x = x;
        viewport_res_y = y;

        Logger::LogDebug("starting with a resolution of ", viewport_res_x, 'x',
                         viewport_res_y);

        glfwMakeContextCurrent(window);

        glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

        Logger::LogDebug("GL_VERSION: ", (const char*)glGetString(GL_VERSION));
        Logger::LogDebug("GL_RENDERER: ",
                         (const char*)glGetString(GL_RENDERER));
        Logger::LogDebug("GL_VENDOR: ", (const char*)glGetString(GL_VENDOR));

        glewExperimental = true; // Needed in core profile
        GLenum glewErr = glewInit();
        
        if (glewErr == GLEW_ERROR_NO_GLX_DISPLAY)
            glewErr = GLEW_OK;

        if (glewErr != GLEW_OK)
        {
            Logger::LogError("Failed to initialize GLEW: ",
                             (const char*)glewGetErrorString(glewErr));
            exit(EXIT_FAILURE);
        }

        rmlui_renderer_.Init(window, viewport_res_x, viewport_res_y);
        glfwSetCursorPosCallback(window, inputs::rmlui_cursor_pos_callback);
        glfwSetMouseButtonCallback(window, inputs::rmlui_mouse_button_callback);
        glfwSetScrollCallback(window, inputs::rmlui_scroll_callback);
        glfwSetKeyCallback(window, inputs::rmlui_key_callback);
        glfwSetCharCallback(window, inputs::rmlui_char_callback);

        glfwSetInputMode(window, GLFW_STICKY_KEYS, GL_TRUE);
        // glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

        ResetMouseScroll();
        glfwPollEvents();
        // glfwSetCursorPos(window, ResX / 2, ResY / 2);

        glClearColor(0.36f, 0.74f, 0.89f, 0.0f);

        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        glEnable(GL_CULL_FACE);

        glEnable(GL_TEXTURE_2D);
        glEnable(GL_LIGHTING);
        glfwSwapInterval(gfx.vSync);

        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        glViewport(0, 0, ResX, ResY);

        GLShadowRenderer::generate_shadows_buffer();

        if (Core::is_editor_mode_on())
        {
            ImGui_ImplGlfw_InitForOpenGL(window, true);
            ImGui_ImplOpenGL3_Init();
            CreateViewportFramebuffer(viewport_res_x, viewport_res_y);
        }

        ShowStartupScreen();
    }

    void OpenGL::StartFrame()
    {
        if (Core::is_editor_mode_on())
        {
            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplGlfw_NewFrame();
        }
    }

    void OpenGL::Render()
    {
        Camera* cam = Camera::get_active_camera();
        if (!cam)
        {
            // Logger::LogError("Cant render with no active camera!");
            return;
        }
        cam->calculate_matrices();

        terrain::Map* map = terrain::Map::GetInstace();

        float max_render_distance = cam->get_farPlane();

        glm::vec3 camPos = cam->get_position();
        glm::vec3 camForward =
            Utils::GetForwardFromRotation(cam->get_rotation());

        const graphics::Cone camCone = graphics::Cone::FromCamera(
            camPos, camForward, cam->get_projection_matrix_(),
            max_render_distance);

        GLShadowRenderer::prepare_shadows();

        const auto* dir_light = ShadowRenderer::GetDirectionalLight();
        const bool do_shadows = dir_light && dir_light->cast_shadows_;

        std::vector<graphics::Frustum> cascadeFrustums;
        size_t cascade_count =
            do_shadows ? GLShadowRenderer::get_cascade_count() : 0;
        cascadeFrustums.reserve(cascade_count);
        for (size_t i = 0; i < cascade_count; i++)
            cascadeFrustums.push_back(graphics::Frustum::FromMatrix(
                GLShadowRenderer::get_cascade_light_matrix(i)));

        std::vector<std::unordered_map<const graphics::MeshBuffers*,
                                       std::vector<const objects::Mesh*>>>
            shadow_batches_per_cascade(cascade_count);
        std::vector<const Renderable*> shadow_unbatched;

        std::unordered_map<objects::BatchKey, std::vector<const objects::Mesh*>,
                           objects::BatchKeyHash>
            color_batches;
        std::vector<const Renderable*> color_unbatched;
        std::vector<const objects::Mesh*> outlined_meshes;

        size_t total_meshes = 0, color_visible = 0, shadow_visible = 0;

        for (const Renderable* object : render_pool)
        {
            if (const objects::Mesh* mesh = object->as_mesh())
            {
                total_meshes++;

                glm::vec3 sphereCenter;
                float sphereRadius;
                mesh->get_world_sphere(sphereCenter, sphereRadius);

                if (camCone.Intersects(sphereCenter, sphereRadius))
                {
                    color_batches[mesh->get_batch_key()].push_back(mesh);
                    color_visible++;

                    if (mesh->get_outline())
                        outlined_meshes.push_back(mesh);
                }

                if (*mesh->cast_shadows && do_shadows)
                {
                    bool visible_anywhere = false;
                    for (size_t i = 0; i < cascade_count; i++)
                    {
                        if (cascadeFrustums[i].IntersectsSphere(sphereCenter,
                                                                sphereRadius))
                        {
                            shadow_batches_per_cascade[i][mesh->get_buffers()]
                                .push_back(mesh);
                            visible_anywhere = true;
                        }
                    }
                    if (visible_anywhere)
                        shadow_visible++;
                }
            }
            else
            {
                color_unbatched.push_back(object);
                shadow_unbatched.push_back(object);
            }
        }

#if 0
        Logger::LogDebug("Culling: ", color_visible, "/", total_meshes,
                            " color, ", shadow_visible, "/", total_meshes,
                            " shadow");
#else
        (void)color_visible;
        (void)shadow_visible;
        (void)total_meshes;
#endif

        GLTerrainRenderer* terrainRenderer = map
            ? dynamic_cast<GLTerrainRenderer*>(
                  graphics::TerrainRenderer::getInstance())
            : nullptr;

        if (do_shadows)
        {
            for (size_t layer = 0; layer < cascade_count; layer++)
            {
                GLShadowRenderer::begin_cascade_layer(layer);

                for (auto& [buffers, meshes] :
                     shadow_batches_per_cascade[layer])
                {
                    if (meshes.size() > 1)
                    {
                        auto prepared =
                            GLShadowRenderer::upload_shadow_instances(meshes);
                        GLShadowRenderer::draw_shadow_instances(prepared);
                    }
                    else
                    {
                        meshes.front()->render_shadow();
                    }
                }

                for (const Renderable* object : shadow_unbatched)
                    object->render_shadow();

                if (terrainRenderer
                    && terrainRenderer->CastsShadowOnCascade(layer,
                                                             cascade_count))
                {
                    terrainRenderer->RenderShadow(layer);
                }
            }
        }
        GLShadowRenderer::cleanup_shadows();

        dynamic_cast<GLMeshRenderer*>(GLMeshRenderer::getInstance())
            ->invalidate_active_shader();

        if (Core::is_editor_mode_on())
        {
            glBindFramebuffer(GL_FRAMEBUFFER, viewport_fbo_ms_);
        }
        glViewport(0, 0, viewport_res_x, viewport_res_y);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT
                | GL_STENCIL_BUFFER_BIT);

        if (map)
        {
            // map->UpdateStreaming(camPos, 2000.0f);
            // map->UpdateStreaming(glm::vec3(0), 2000.0f);

            graphics::TerrainRenderer::getInstance()->render(*map);
        }

        for (auto& [key, meshes] : color_batches)
        {
            if (meshes.size() > 1)
                GLMeshRenderer::getInstance()->renderInstanced(meshes);
            else
                meshes.front()->render();
        }
        for (const Renderable* object : color_unbatched)
            object->render();

        GLShadowRenderer::debug_draw_lights();
        Debug::getInstance()->RenderAllLines();

        Skybox::getInstance()->render();

        OutlineRenderer::getInstance()->render(outlined_meshes);

        if (Core::is_editor_mode_on())
        {
            glDisable(GL_SCISSOR_TEST);

            glBindFramebuffer(GL_READ_FRAMEBUFFER, viewport_fbo_ms_);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, viewport_fbo_resolve_);
            glBlitFramebuffer(0, 0, viewport_width_, viewport_height_, 0, 0,
                              viewport_width_, viewport_height_,
                              GL_COLOR_BUFFER_BIT, GL_NEAREST);

            glBindFramebuffer(GL_READ_FRAMEBUFFER, viewport_fbo_resolve_);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
            glBlitFramebuffer(0, 0, viewport_width_, viewport_height_, 0, 0,
                              viewport_width_, viewport_height_,
                              GL_COLOR_BUFFER_BIT, GL_NEAREST);

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            rmlui_renderer_.Render();

            glDisable(GL_SCISSOR_TEST);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, viewport_fbo_resolve_);
            glBlitFramebuffer(0, 0, viewport_width_, viewport_height_, 0, 0,
                              viewport_width_, viewport_height_,
                              GL_COLOR_BUFFER_BIT, GL_NEAREST);

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }
        else
        {
            rmlui_renderer_.Render();
        }
    }

    bool OpenGL::Refresh()
    {
        if (Core::is_editor_mode_on())
        {
            glViewport(0, 0, viewport_res_x, viewport_res_y);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        }
        render_pool.clear();
        lights_pool.clear();
        spot_lights_pool.clear();
        glfwSwapBuffers(window);
        glfwPollEvents();

        bool stay_open = glfwWindowShouldClose(window) == 0
            && glfwGetKey(window, GLFW_KEY_ESCAPE) != GLFW_PRESS;

        if (!stay_open)
        {
            rmlui_renderer_.Shutdown();
            if (Core::is_editor_mode_on())
            {
                ImGui_ImplOpenGL3_Shutdown();
                ImGui_ImplGlfw_Shutdown();
            }
        }

        return stay_open;
    }

    void OpenGL::CreateViewportFramebuffer(int width, int height)
    {
        if (width <= 0 || height <= 0)
            return;

        viewport_width_ = width;
        viewport_height_ = height;

        if (RmlUiRenderer::instance_)
            RmlUiRenderer::instance_->Resize(width, height);

        GraphicApi::viewport_res_x = width;
        GraphicApi::viewport_res_y = height;

        glGenFramebuffers(1, &viewport_fbo_ms_);
        glBindFramebuffer(GL_FRAMEBUFFER, viewport_fbo_ms_);

        glGenRenderbuffers(1, &viewport_color_rbo_ms_);
        glBindRenderbuffer(GL_RENDERBUFFER, viewport_color_rbo_ms_);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, viewport_samples_,
                                         GL_RGB8, width, height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                                  GL_RENDERBUFFER, viewport_color_rbo_ms_);

        glGenRenderbuffers(1, &viewport_depth_rbo_ms_);
        glBindRenderbuffer(GL_RENDERBUFFER, viewport_depth_rbo_ms_);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, viewport_samples_,
                                         GL_DEPTH24_STENCIL8, width, height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT,
                                  GL_RENDERBUFFER, viewport_depth_rbo_ms_);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            Logger::LogError("Viewport MSAA framebuffer is "
                             "not complete!");

        glGenFramebuffers(1, &viewport_fbo_resolve_);
        glBindFramebuffer(GL_FRAMEBUFFER, viewport_fbo_resolve_);

        glGenTextures(1, &viewport_color_tex_);
        glBindTexture(GL_TEXTURE_2D, viewport_color_tex_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB,
                     GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                               GL_TEXTURE_2D, viewport_color_tex_, 0);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            Logger::LogError("Viewport resolve "
                             "framebuffer is "
                             "not complete!");

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void OpenGL::ResizeViewportFramebuffer(int width, int height)
    {
        if (width <= 0 || height <= 0)
            return;
        if (width == viewport_width_ && height == viewport_height_)
            return;

        if (viewport_fbo_ms_)
        {
            glDeleteFramebuffers(1, &viewport_fbo_ms_);
            glDeleteRenderbuffers(1, &viewport_color_rbo_ms_);
            glDeleteRenderbuffers(1, &viewport_depth_rbo_ms_);
            glDeleteFramebuffers(1, &viewport_fbo_resolve_);
            glDeleteTextures(1, &viewport_color_tex_);
        }
        CreateViewportFramebuffer(width, height);
    }

    bool OpenGL::IsKeyPressed(int key) const
    {
        return glfwGetKey(window, (int)key) == GLFW_PRESS;
    };

    glm::vec2 OpenGL::GetCursorPos() const
    {
        double x, y;
        glfwGetCursorPos(window, &x, &y);

        return glm::vec2(x, y);
    }

    void OpenGL::SetCursorPos(double x, double y) const
    {
        glfwSetCursorPos(window, x, y);
    }

    bool OpenGL::GetMouseButtonPressed(int button) const
    {
        return glfwGetMouseButton(window, button);
    }

    void OpenGL::SetMouseVisibility(bool visible) const
    {
        if (visible)
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        else
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_HIDDEN);
    }

    void OpenGL::ScrollCallback(GLFWwindow* window, double xoffset,
                                double yoffset)
    {
        scroll_offset += yoffset;

        if (previous_scroll_callback)
            previous_scroll_callback(window, xoffset, yoffset);
    }

    double OpenGL::GetMouseScroll() const
    {
        return scroll_offset;
    }

    void OpenGL::ResetMouseScroll()
    {
        scroll_offset = 0.0;
    }

    bool OpenGL::IsWindowFocused() const
    {
        return glfwGetWindowAttrib(window, GLFW_FOCUSED);
    }

    void OpenGL::RequestQuit() const
    {
        glfwSetWindowShouldClose(window, GLFW_TRUE);
    }

} // namespace raphEngine::graphics::ogl
