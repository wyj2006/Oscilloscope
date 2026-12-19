export QT_QPA_PLATFORM=linuxfb
export QT_QPA_FB_DRM=1
export LD_LIBRARY_PATH=/usr/local/qt6/lib:$LD_LIBRARY_PATH
export QT_MESSAGE_PATTERN='%{file}:%{line} [%{type}] %{function}: %{message}'