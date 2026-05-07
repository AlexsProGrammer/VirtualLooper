/*
  ==============================================================================

    Main.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Application entry point for the JUCE Loop Station application

  ==============================================================================
*/

#include <JuceHeader.h>
// #include <juce_android/juce_android.h> // Include the main JUCE Android
// header
#include "MainComponent.h"
#include "Tests/TestRunner.h"

#if JUCE_WINDOWS
  #include <dwmapi.h>
  #pragma comment(lib, "dwmapi.lib")
#endif

//==============================================================================
class JUCELoopStationApplication : public juce::JUCEApplication {
 public:
  //==============================================================================
  JUCELoopStationApplication() {}

  const juce::String getApplicationName() override { return "VirtualLooper"; }
  const juce::String getApplicationVersion() override { return "0.3.0"; }
  bool moreThanOneInstanceAllowed() override { return false; }

  //==============================================================================
  void initialise(const juce::String& commandLine) override {
    // Check for test run argument
    if (commandLine.contains("--run-tests")) {
      // Create a logger that writes to stdout for CI/terminal usage
      juce::FileLogger logger(
          juce::File::getCurrentWorkingDirectory().getChildFile("test_log.txt"),
          "Test Log");
      juce::Logger::setCurrentLogger(&logger);

      // Also print to standard out directly
      std::cout << "Running in Test Mode..." << std::endl;

      TestRunner::getInstance().runAllTests();

      // Remove logger
      juce::Logger::setCurrentLogger(nullptr);

      quit();
      return;
    }

    // Initialize the main window with our content component
    mainWindow.reset(new MainWindow(getApplicationName()));
  }

  void shutdown() override {
    // Clean up resources
    mainWindow = nullptr;
  }

  //==============================================================================
  void systemRequestedQuit() override { quit(); }

  void anotherInstanceStarted(const juce::String& commandLine) override {
    (void)commandLine;  // Silence unreferenced parameter warning
    // When another instance of the app is launched while this one is running,
    // bring this instance to the front
    mainWindow->toFront(true);
  }

  //==============================================================================
  class MainWindow : public juce::DocumentWindow {
   public:
    MainWindow(juce::String name)
        : DocumentWindow(name, juce::Colours::darkgrey,
                         DocumentWindow::allButtons) {
#if JUCE_IOS
      setUsingNativeTitleBar(true);
      // For mobile devices, use full screen in landscape orientation
      setFullScreen(true);

      // Enable landscape orientations
      juce::Desktop& desktop = juce::Desktop::getInstance();
      desktop.setOrientationsEnabled(
          juce::Desktop::DisplayOrientation::rotatedClockwise |
          juce::Desktop::DisplayOrientation::rotatedAntiClockwise);

      // Create content first
      auto* mainComp = new MainComponent();
      setContentOwned(mainComp, true);

      // Apply initial size - IMPORTANT: delay to let system adjust to landscape
      juce::MessageManager::callAsync([this]() {
        // Ensure we size properly after orientation has been applied
        const auto& displays = juce::Desktop::getInstance().getDisplays();
        const auto& display = displays.getMainDisplay();
        auto bounds = display.userArea;

        // For iOS/Android in landscape, ensure width > height
        int newWidth = bounds.getWidth();
        int newHeight = bounds.getHeight();

        // Force landscape dimensions (width should be larger than height)
        if (newWidth < newHeight) {
          std::swap(newWidth, newHeight);
        }

        setSize(newWidth, newHeight);

        // Ensure content component fills the window
        if (auto* content = getContentComponent()) {
          content->setBounds(getLocalBounds());
          content->repaint();
        }
      });

      // Remove title bar and borders on mobile for full-screen appearance
      setTitleBarHeight(0);
      setResizable(false, false);
#elif JUCE_ANDROID  // || JUCE_IOS
      // Hide native title bar on Android
      setUsingNativeTitleBar(false);
      setTitleBarHeight(0);

      // Set content component
      auto* mainComp = new MainComponent();
      setContentOwned(mainComp, true);

      // Go fullscreen
      setFullScreen(true);

      // Make sure we're visible
      setVisible(true);
// #elif JUCE_ANDROID
//     // For newer Android versions, use this approach
//     juce::MessageManager::callAsync([]() {
//         #if JUCE_ANDROID
//         extern juce::android::activity::Activity* juce_android_activity;
//         if (auto* activity = juce_android_activity)
//         {
//             auto* env = juce::JNIEnvironment::get();

//             if (activity != nullptr && env != nullptr)
//             {
//                 // Get the window
//                 jclass activityClass = env->GetObjectClass(activity);
//                 jmethodID getWindowMethod = env->GetMethodID(activityClass,
//                 "getWindow", "()Landroid/view/Window;"); jobject window =
//                 env->CallObjectMethod(activity, getWindowMethod);

//                 if (window != nullptr)
//                 {
//                     // Get the window decorView
//                     jclass windowClass = env->GetObjectClass(window);
//                     jmethodID getDecorViewMethod =
//                     env->GetMethodID(windowClass, "getDecorView",
//                     "()Landroid/view/View;"); jobject decorView =
//                     env->CallObjectMethod(window, getDecorViewMethod);

//                     if (decorView != nullptr)
//                     {
//                         // Set window flags for fullscreen
//                         jmethodID setSystemUiVisibility =
//                         env->GetMethodID(env->GetObjectClass(decorView),
//                             "setSystemUiVisibility", "(I)V");

//                         jint flags = 0x00001000 | 0x00000004 | 0x00000002 |
//                         0x00000400 | 0x00000100 | 0x00000200;
//                         env->CallVoidMethod(decorView, setSystemUiVisibility,
//                         flags);

//                         // Clean up references
//                         env->DeleteLocalRef(decorView);
//                     }
//                     env->DeleteLocalRef(windowClass);
//                 }
//                 env->DeleteLocalRef(window);
//                 env->DeleteLocalRef(activityClass);
//             }
//         }
//         #endif
//     });
#else
      // Desktop behavior remains the same
      setUsingNativeTitleBar(true);
      setContentOwned(new MainComponent(), true);
      setResizable(true, true);
      setResizeLimits(700, 500, 10000, 10000);  // 1000; 650
      centreWithSize(1024, 700);
      
      // Enable dark mode for the window wrapper (title bar, minimize/maximize/close)
      // This needs to be called after the window is realized (after setVisible)
#endif

      setVisible(true);

#if JUCE_WINDOWS
      // Enable dark mode for the window wrapper AFTER it's realized
      // Use a message callback to ensure the window peer has been created
      juce::MessageManager::callAsync([this]()
      {
          if (auto peer = getPeer())
          {
              if (auto hwnd = (HWND)peer->getNativeHandle())
              {
                  // DWMWA_USE_IMMERSIVE_DARK_MODE = 20 for Windows 10/11
                  // This makes the title bar, minimize/maximize/close buttons follow dark mode
                  BOOL useDarkMode = TRUE;
                  ::DwmSetWindowAttribute(hwnd, 20, &useDarkMode, sizeof(useDarkMode));
              }
          }
      });
#endif

#if JUCE_LINUX
      // On Linux/X11 the window manager does not automatically deliver mouse
      // events to a newly mapped window until the pointer enters its bounds or
      // focus is explicitly granted. Request focus asynchronously (after the
      // native peer has been fully realized) so buttons respond immediately
      // without the user having to move the window first.
      juce::MessageManager::callAsync([this]() { toFront(true); });
#endif
    }

    void closeButtonPressed() override {
      // Signal the settings flush thread to start writing immediately so it
      // has the maximum time to finish before the destructor's flushSync()
      // calls stopThread(). This makes shutdown feel instant to the user.
      if (auto* mainComp = dynamic_cast<MainComponent*>(getContentComponent()))
        mainComp->getSettingsManager().beginShutdown();

      JUCEApplication::getInstance()->systemRequestedQuit();
    }

#if JUCE_IOS  // || JUCE_ANDROID
    // Handle orientation changes for mobile devices
    void parentSizeChanged() override {
      // Handle orientation changes - make sure we fill the screen
      const auto& displays = juce::Desktop::getInstance().getDisplays();
      const auto& display =
          displays.getMainDisplay();  // Use this instead of getMainDisplay()
                                      // for ios - maybe for andorid:
                                      // getDisplayForPoint({})

      // Get the proper screen bounds and ensure landscape orientation
      auto screenBounds = display.userArea;
      int screenWidth = screenBounds.getWidth();
      int screenHeight = screenBounds.getHeight();

      // Force landscape mode - width should be greater than height
      if (screenWidth < screenHeight) {
        std::swap(screenWidth, screenHeight);
      }

      // Update our size to match the screen size in landscape
      setSize(screenWidth, screenHeight);

      // Ensure content fills our bounds exactly
      if (auto* content = getContentComponent()) {
        content->setBounds(0, 0, getWidth(), getHeight());
        content->repaint();  // Force a repaint to update the display
      }
    }

    // // Add this to your MainWindow class
    // void activeWindowStatusChanged() override
    // {
    // #if JUCE_ANDROID
    //     // When app regains focus, ensure it stays fullscreen
    //     if (isActiveWindow() && isVisible())
    //     {
    //         if (auto* peer = getPeer())
    //         {
    //             auto* nativeHandle = peer->getNativeHandle();
    //             if (nativeHandle != nullptr)
    //             {
    //                 auto* env = juce::JNIEnvironment::get();
    //                 jobject viewComponent =
    //                 static_cast<jobject>(nativeHandle);

    //                 if (env != nullptr)
    //                 {
    //                     jclass viewClass =
    //                     env->FindClass("android/view/View"); jmethodID
    //                     setSystemUiVisibilityMethod = env->GetMethodID(
    //                         viewClass, "setSystemUiVisibility", "(I)V");

    //                     jint flag = 0x00001000 //
    //                     SYSTEM_UI_FLAG_IMMERSIVE_STICKY
    //                             | 0x00000004 // SYSTEM_UI_FLAG_FULLSCREEN
    //                             | 0x00000002 //
    //                             SYSTEM_UI_FLAG_HIDE_NAVIGATION | 0x00000400
    //                             // SYSTEM_UI_FLAG_LAYOUT_STABLE | 0x00000100
    //                             // SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION |
    //                             0x00000200; //
    //                             SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN

    //                     env->CallVoidMethod(viewComponent,
    //                     setSystemUiVisibilityMethod, flag);
    //                     env->DeleteLocalRef(viewClass);
    //                 }
    //             }
    //         }
    //     }
    // #endif
    // }

    void resized() override {
      // Ensure content always fills our entire area
      if (auto* content = getContentComponent()) {
        content->setBounds(getLocalBounds());
      }

      // Call the parent's resized method
      DocumentWindow::resized();
    }
#endif

   private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainWindow)
  };

 private:
  std::unique_ptr<MainWindow> mainWindow;
};

//==============================================================================
// This macro generates the main() function for the application
START_JUCE_APPLICATION(JUCELoopStationApplication)
