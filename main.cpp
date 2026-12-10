#include "funciones.h"

using namespace Gdiplus;

HWND boton1,boton2,boton3,boton4,boton5,boton6,boton7,boton8,hListView,ventana1,ventana2,v_camara,camara_prueba,control_camara,hComboCamaras;;
ULONG_PTR gdiplusToken;
Image* imagen = NULL;
wchar_t ruta[MAX_PATH];
wchar_t directorio[MAX_PATH];
wchar_t archivo[MAX_PATH] = { 0 };
Bitmap* pPngImage = NULL;
#include <shlobj.h>
int animacionPaso = 0;
bool enProcesoEscaneo = false;
cv::Mat imagenCompletaAnim;
std::vector<cv::Rect> todasLasCajas;
std::vector<std::string> todasLasEtiquetas;
cv::VideoCapture cap;
cv::Mat currentFrame;
int tipo_camara = -1, band,indiceSeleccionado;
cv::dnn::Net g_yoloNet;
bool g_isModelLoaded = false;
const int INPUT_WIDTH = 640;
const int INPUT_HEIGHT = 640;
Gdiplus::Image* imagenAcerca = NULL;

std::wstring ObtenerRutaExe()
{

    GetModuleFileNameW(NULL, ruta, MAX_PATH);

    std::wstring resultado(ruta);

    resultado.resize(resultado.find_last_of(L"\\/") + 1);

    return resultado;
}

std::wstring ObtenerRutaCarpetaAnalisis() {
    wchar_t path[MAX_PATH];
    // Obtiene la ruta de la carpeta "Imágenes" (CSIDL_MYPICTURES) del usuario actual
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_MYPICTURES, NULL, 0, path))) {
        std::wstring rutaAnalisis = std::wstring(path) + L"\\analisis";

        // Crear la carpeta si no existe
        CreateDirectoryW(rutaAnalisis.c_str(), NULL);

        return rutaAnalisis + L"\\";
    }
    // Si por alguna razón falla, regresa la ruta local del EXE como respaldo
    return ObtenerRutaExe();
}

std::string ObtenerRutaModeloLocal() {
    wchar_t tempPath[MAX_PATH];
    GetTempPathW(MAX_PATH, tempPath);

    std::wstring rutaDestinoW = std::wstring(tempPath) + L"mbmanager2.onnx";
    std::wstring rutaOrigenW = ObtenerRutaExe() + L"mbmanager2.onnx";

    CopyFileW(rutaOrigenW.c_str(), rutaDestinoW.c_str(), FALSE);

    char rutaFinalA[MAX_PATH];
    WideCharToMultiByte(CP_ACP, 0, rutaDestinoW.c_str(), -1, rutaFinalA, sizeof(rutaFinalA), NULL, NULL);

    return std::string(rutaFinalA);
}


bool CargarModeloLocal(const std::string& rutaOnnx) {
    try {
        g_yoloNet = cv::dnn::readNetFromONNX(rutaOnnx);

        if (g_yoloNet.empty()) {
            g_isModelLoaded = false;
            return false;
        }
        g_yoloNet.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);
        g_yoloNet.setPreferableTarget(cv::dnn::DNN_TARGET_CPU);

        g_isModelLoaded = true;
        return true;
    } catch (const cv::Exception& e) {
        g_isModelLoaded = false;
        return false;
    }
}

void EjecutarInspeccion(cv::Mat& frameActual) {
    if (!g_isModelLoaded || frameActual.empty()) {
        return;
    }

    cv::Mat blob;

    cv::dnn::blobFromImage(frameActual, blob, 1.0 / 255.0,
                           cv::Size(INPUT_WIDTH, INPUT_HEIGHT),
                           cv::Scalar(0, 0, 0), true, false);

    g_yoloNet.setInput(blob);
    cv::Mat detecciones = g_yoloNet.forward();

}


void CargarImagen(const wchar_t* rutaImagen)
{
    if (imagen) {
        delete imagen;
        imagen = nullptr;
    }

    imagen = new Image(rutaImagen);

    if (imagen->GetLastStatus() != Ok) {
        delete imagen;
        imagen = nullptr;
        MessageBoxW(ventana1, L"No se pudo cargar la imagen", L"Error", MB_OK | MB_ICONERROR);
        return;
    }

    wcscpy_s(ruta, MAX_PATH, rutaImagen);

    InvalidateRect(ventana1, NULL, TRUE);
}


// Función para listar las webcams y rellenar un ComboBox
void ListarWebcamsEnComboBox(HWND hComboBox) {
    // Limpiar el ComboBox por si ya tenía elementos
    SendMessage(hComboBox, CB_RESETCONTENT, 0, 0);

    HRESULT hr = CoInitialize(NULL);
    if (FAILED(hr)) return;

    ICreateDevEnum* pSysDevEnum = NULL;
     hr = CoCreateInstance(CLSID_SystemDeviceEnum, NULL, CLSCTX_INPROC_SERVER, IID_ICreateDevEnum, (void**)&pSysDevEnum);
    if (FAILED(hr)) {
        CoUninitialize();
        return;
    }

    IEnumMoniker* pEnumCat = NULL;
    hr = pSysDevEnum->CreateClassEnumerator(CLSID_VideoInputDeviceCategory, &pEnumCat, 0);

    if (hr == S_OK) {
        IMoniker* pMoniker = NULL;
        ULONG cFetched;
        int index = 0;

        while (pEnumCat->Next(1, &pMoniker, &cFetched) == S_OK) {
            IPropertyBag* pPropBag = NULL;
            hr = pMoniker->BindToStorage(0, 0, IID_IPropertyBag, (void**)&pPropBag);

            if (SUCCEEDED(hr)) {
                VARIANT var;
                VariantInit(&var);
                // Obtener el nombre descriptivo de la cámara
                hr = pPropBag->Read(L"FriendlyName", &var, 0);
                if (SUCCEEDED(hr)) {
                    // Convertir de WCHAR* a char* para WinAPI estándar
                    char cameraName[256];
                    WideCharToMultiByte(CP_ACP, 0, var.bstrVal, -1, cameraName, sizeof(cameraName), NULL, NULL);

                    // Agregar el nombre al ComboBox
                    SendMessage(hComboBox, CB_ADDSTRING, 0, (LPARAM)cameraName);

                    VariantClear(&var);
                }
                pPropBag->Release();
            }
            pMoniker->Release();
            index++;
        }
        pEnumCat->Release();
    }
    pSysDevEnum->Release();
    CoUninitialize();

    // Seleccionar por defecto la primera cámara si existe
    if (SendMessage(hComboBox, CB_GETCOUNT, 0, 0) > 0) {
        SendMessage(hComboBox, CB_SETCURSEL, 0, 0);
    }
}




// Crear el ListView
void CrearListView(HWND hwnd)
{
    hListView = CreateWindowEx(
        WS_EX_CLIENTEDGE,
        WC_LISTVIEW,
        "H",
        WS_VISIBLE | WS_CHILD | LVS_REPORT | LVS_SINGLESEL,
        960, 65,        // Posición X, Y
        300, 550,       // Ancho, Alto
        hwnd,
        (HMENU)ID_LISTVIEW,
        GetModuleHandle(NULL),
        NULL
    );

    ListView_SetExtendedListViewStyle(hListView,
        LVS_EX_FULLROWSELECT |
        LVS_EX_GRIDLINES |
        LVS_EX_DOUBLEBUFFER);

    ShowScrollBar(hListView, SB_HORZ, FALSE);
}

// Agregar la columna "Resultados"
void AgregarColumna()
{
    LVCOLUMN columna = {};
    columna.mask = LVCF_TEXT | LVCF_WIDTH;
    columna.pszText = (LPSTR)"Resultados del analisis";
    columna.cx = 250;   // Ancho de la columna

    ListView_InsertColumn(hListView, 0, &columna);
}


void AgregarResultado(const char* texto)
{
    int total = ListView_GetItemCount(hListView);

    LVITEM item = {};
    item.mask = LVIF_TEXT;
    item.iItem = total;
    item.iSubItem = 0;
    item.pszText = (LPSTR)texto;

    ListView_InsertItem(hListView, &item);
}

/*  Declare Windows procedure  */
LRESULT CALLBACK WindowProcedure (HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)                  /* handle the messages */
    {
        case WM_CLOSE:
            if(hwnd == ventana2 || hwnd == v_camara){
                ShowWindow(hwnd,HIDE_WINDOW);
            }
            else if(hwnd== ventana1){
                if (imagen) delete imagen;
                     GdiplusShutdown(gdiplusToken);
                PostQuitMessage(0);
            }
            break;

        case WM_CREATE:
            {

            std::wstring rutaAcerca = ObtenerRutaExe() + L"resources/acerca.png";
            imagenAcerca = new Gdiplus::Image(rutaAcerca.c_str());

            std::wstring rutaInicial = ObtenerRutaExe() + L"resources/screen.jpg";
            CargarImagen(rutaInicial.c_str());

            boton1 = CreateWindowEx(0,"button","LOAD",WS_VISIBLE|WS_CHILD|BS_OWNERDRAW,90,620,180,25,ventana1,(HMENU)bt1,0,0);
            boton2 = CreateWindowEx(0,"button","SCAN",WS_VISIBLE|WS_CHILD|BS_OWNERDRAW,370,620,180,25,ventana1,(HMENU)bt2,0,0);
            boton4 = CreateWindowEx(0,"button","CAMERA",WS_VISIBLE|WS_CHILD|BS_OWNERDRAW,670,620,180,25,ventana1,(HMENU)bt4,0,0);
            boton3 = CreateWindowEx(0,"button","Log Out",WS_VISIBLE|WS_CHILD|BS_OWNERDRAW,1150,20,100,25,ventana1,(HMENU)bt3,0,0);
            boton5 = CreateWindowEx(0,"button","About",WS_VISIBLE|WS_CHILD|BS_OWNERDRAW,1150,620,100,25,ventana1,(HMENU)bt5,0,0);

            // Crear el ListView
            CrearListView(ventana1);
            AgregarColumna();

        }
            break;


case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc1;
        HFONT hOldFont;

        hdc1 = BeginPaint(hwnd, &ps);

        HFONT hFont = CreateFont(18, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                   CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                                   DEFAULT_PITCH | FF_SWISS, "Calibri");

        hOldFont = (HFONT)SelectObject(hdc1, hFont);
        SetTextColor(hdc1, RGB(0, 0, 0));
        SetBkMode(hdc1, TRANSPARENT);          // Fondo transparente

        if (hwnd == ventana1)
        {

            TextOut(hdc1, 20, 15, "MDS AI SCRAP SCAN v1.0 TEST VERSION", 35);
            TextOut(hdc1, 960, 25, "ANALISIS", 9);

if (imagen) {
    Graphics graficos(hdc1);
    graficos.DrawImage(imagen, 20, 50, 918, 542);  // x, y, ancho, alto

    if (enProcesoEscaneo) {
        int w = 306;
        int h = 271;
        int startX = 20;
        int startY = 50;

        HPEN hPenCyan = CreatePen(PS_SOLID, 2, RGB(0, 255, 255));
        HPEN hOldPen = (HPEN)SelectObject(hdc1, hPenCyan);

        MoveToEx(hdc1, startX + w, startY, NULL); LineTo(hdc1, startX + w, startY + 542);
        MoveToEx(hdc1, startX + (w * 2), startY, NULL); LineTo(hdc1, startX + (w * 2), startY + 542);
        MoveToEx(hdc1, startX, startY + h, NULL); LineTo(hdc1, startX + 918, startY + h);

        SelectObject(hdc1, hOldPen);
        DeleteObject(hPenCyan);

        if (animacionPaso >= 1 && animacionPaso <= 6) {
            int col = (animacionPaso - 1) % 3;
            int fila = (animacionPaso - 1) / 3;

            int posX = startX + (col * w);
            int posY = startY + (fila * h);

            Graphics gOverlay(hdc1);
            SolidBrush brushAmarillo(Color(90, 255, 255, 0));
            gOverlay.FillRectangle(&brushAmarillo, posX, posY, w, h);

            Pen penBorde(Color(255, 255, 255, 0), 3);
            gOverlay.DrawRectangle(&penBorde, posX, posY, w, h);
        }
    }
}



            if(band > 0){
             if (!currentFrame.empty())
             {
                 cv::Mat displayFrame = currentFrame.clone();

                 int centroX = displayFrame.cols / 2;
                 int centroY = displayFrame.rows / 2;

                 static float contadorAnim = 0.0f;
                 contadorAnim += 0.20f;

                 int animacion = (int)(sin(contadorAnim) * 4.0f);

                 int anchoBox = 500;
                 int altoBox = 360;
                 int x1 = centroX - (anchoBox / 2) - animacion;
                 int y1 = centroY - (altoBox / 2) - animacion;
                 int x2 = centroX + (anchoBox / 2) + animacion;
                 int y2 = centroY + (altoBox / 2) + animacion;

                 int longitudCodo = 35;
                 cv::Scalar colorVerde(0, 255, 0);
                 int grosorLinea = 2;

                 cv::line(displayFrame, cv::Point(x1, y1), cv::Point(x1 + longitudCodo, y1), colorVerde, grosorLinea);
                 cv::line(displayFrame, cv::Point(x1, y1), cv::Point(x1, y1 + longitudCodo), colorVerde, grosorLinea);

                 cv::line(displayFrame, cv::Point(x2, y1), cv::Point(x2 - longitudCodo, y1), colorVerde, grosorLinea);
                 cv::line(displayFrame, cv::Point(x2, y1), cv::Point(x2, y1 + longitudCodo), colorVerde, grosorLinea);

                 cv::line(displayFrame, cv::Point(x1, y2), cv::Point(x1 + longitudCodo, y2), colorVerde, grosorLinea);
                 cv::line(displayFrame, cv::Point(x1, y2), cv::Point(x1, y2 - longitudCodo), colorVerde, grosorLinea);

                 cv::line(displayFrame, cv::Point(x2, y2), cv::Point(x2 - longitudCodo, y2), colorVerde, grosorLinea);
                 cv::line(displayFrame, cv::Point(x2, y2), cv::Point(x2, y2 - longitudCodo), colorVerde, grosorLinea);

                 cv::putText(
                     displayFrame,
                     "Please center the motherboard with the power input on the left.",
                     cv::Point(50, 50),
                     cv::FONT_HERSHEY_SIMPLEX,
                     0.6,
                     cv::Scalar(0, 255, 255),
                     2,
                     cv::LINE_AA
                 );

                 cv::line(displayFrame, cv::Point(centroX - 20, centroY), cv::Point(centroX + 20, centroY), cv::Scalar(0, 0, 255), 2);
                 cv::line(displayFrame, cv::Point(centroX, centroY - 20), cv::Point(centroX, centroY + 20), cv::Scalar(0, 0, 255), 2);


                 RECT rect;
                 GetClientRect(ventana1, &rect);
                 int clientWidth = rect.right - rect.left;
                 int clientHeight = rect.bottom - rect.top;

                 int destX = 20;
                 int destY = 50;
                 int destWidth = 918;
                 int destHeight = 542;

                 cv::Mat bgraFrame;
                 cv::cvtColor(displayFrame, bgraFrame, cv::COLOR_BGR2BGRA);

                 BITMAPINFO bmi = {};
                 bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                 bmi.bmiHeader.biWidth = bgraFrame.cols;
                 bmi.bmiHeader.biHeight = -bgraFrame.rows;
                 bmi.bmiHeader.biPlanes = 1;
                 bmi.bmiHeader.biBitCount = 32;
                 bmi.bmiHeader.biCompression = BI_RGB;

                 StretchDIBits(
                     hdc1,
                     destX, destY, destWidth, destHeight,
                     0, 0, bgraFrame.cols, bgraFrame.rows,
                     bgraFrame.data,
                     &bmi,
                     DIB_RGB_COLORS,
                     SRCCOPY
                 );
               }
            }
        }
        else if (hwnd == ventana2)
        {

            if (imagenAcerca && imagenAcerca->GetLastStatus() == Gdiplus::Ok) {
                Graphics graficos(hdc1);
                graficos.DrawImage(imagenAcerca, 20, 200, 280, 100); // Ajusta X, Y, Ancho y Alto de tu PNG
            }

            TextOut(hdc1, 20, 20, "Desarrollado por Manuel Angel Gómez Caballero", 48);
            TextOut(hdc1, 20, 40, "Instituto Tecnologico Superior de Cintalapa", 45);
            TextOut(hdc1, 20, 60, "Programa desarrollado para Lenovo Centro Tecnologico", 52);
            TextOut(hdc1, 20, 80, "Apodaca Nuevo Leon, Agosto - Diciembre 2026", 45);
            TextOut(hdc1, 20, 140, "Este software no fue aprobado ni desarrollado por Software Solutions", 69);
            TextOut(hdc1, 20, 160, "El uso de este software en planta esta limitado a uso experimental", 67);
            TextOut(hdc1, 20, 180, "Este software no puede ser comercializado ni distribuido", 56);
        }

        else if (hwnd == v_camara)
        {
            TextOut(hdc1, 20, 15, "Please select a camera:", 23);
        }
        else if(hwnd == control_camara){
            RECT rect;
            GetClientRect(hwnd, &rect);
            HBRUSH hBrush = CreateSolidBrush(RGB(0, 0, 0));
            FillRect(hdc1, &rect, hBrush);
            DeleteObject(hBrush);
        }

        SelectObject(hdc1, hOldFont);
        DeleteObject(hFont);
        EndPaint(hwnd, &ps);
    }
    break;

        case WM_COMMAND:
            {
if (wParam == bt2) {
    if (wcslen(archivo) == 0) {
        MessageBox(ventana1, "Please load an image first using the LOAD button.", "Warning", MB_OK | MB_ICONWARNING);
        break;
    }

if (!g_isModelLoaded) {
        if (!CargarModeloLocal(ObtenerRutaModeloLocal())) {
            MessageBox(ventana1, "Error al conectar YOLO", "Error", MB_OK | MB_ICONERROR);
            break;
        }
    }

    ListView_DeleteAllItems(hListView);
    AgregarResultado("Iniciando analisis...");

    char rutaAncha[MAX_PATH];
    WideCharToMultiByte(CP_ACP, 0, archivo, -1, rutaAncha, sizeof(rutaAncha), NULL, NULL);

    cv::Mat imagenOriginal = cv::imread(rutaAncha);
    if (imagenOriginal.empty()) {
        MessageBox(ventana1, "No se pudo cargar la imagen seleccionada.", "Error", MB_OK | MB_ICONERROR);
        break;
    }

    cv::resize(imagenOriginal, imagenCompletaAnim, cv::Size(918, 542));

    enProcesoEscaneo = true;
    animacionPaso = 0;

    SetTimer(ventana1, 2, 300, NULL);
}
            if(wParam == bt3){
                PostQuitMessage (0);

            }
            else if(wParam== bt5){
                ShowWindow(ventana2,SW_SHOW);
            }
            if(wParam ==bt4){
                ShowWindow(v_camara,SW_SHOW);

                if (hComboCamaras == NULL) {
                    hComboCamaras = CreateWindowEx(
                        0, "COMBOBOX", "",
                        WS_VISIBLE | WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL,
                        20, 50, 300, 200,          // Posición X, Y, Ancho, Alto dentro de v_camara
                        v_camara,                  // Padre
                        (HMENU)ID_COMBO_CAMARAS,   // ID
                        GetModuleHandle(NULL),
                        NULL);
                }
                    if (boton6 == NULL) {
                    boton6 = CreateWindowEx(
                        0, "button", "Confirm",
                        WS_VISIBLE | WS_CHILD | 0,
                        140, 100, 180, 25,  // Ajusta la posición Y para que no se encime con el ComboBox
                        v_camara,
                        (HMENU)bt6,
                        GetModuleHandle(NULL),
                        NULL
                    );


                }


                    if (boton7 == NULL) {
                    boton7 = CreateWindowEx(
                        0, "button", "EXIT",
                        WS_VISIBLE | WS_CHILD | 0,
                        140, 5, 60, 60,  // Ajusta la posición Y para que no se encime con el ComboBox
                        control_camara,
                        (HMENU)bt7,
                        GetModuleHandle(NULL),
                        NULL
                    );
                }
                if(boton8 == NULL){
                    boton8 = CreateWindowEx(
                    0, "button", "TAKE",
                    WS_VISIBLE | WS_CHILD | 0,
                    30, 5, 60,60, control_camara, (HMENU)bt8, 0, 0);
                }

                ListarWebcamsEnComboBox(hComboCamaras);
                indiceSeleccionado = SendMessage(hComboCamaras, CB_GETCURSEL, 0, 0);

            }

            if (LOWORD(wParam) == bt1 && HIWORD(wParam) == BN_CLICKED)
            {
                 OPENFILENAMEW explorar = { 0 };

                 explorar.lStructSize = sizeof(OPENFILENAMEW);
                 explorar.hwndOwner   = ventana1;
                 explorar.lpstrFile   = archivo;
                 explorar.nMaxFile    = MAX_PATH;
                 explorar.lpstrFilter = L"Archivos JPG\0*.jpg;*.jpeg;*\0Todos los archivos\0*.*\0";
                 explorar.nFilterIndex = 1;
                 explorar.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
                 explorar.lpstrDefExt = L"jpg";

                 if (GetOpenFileNameW(&explorar))
                 {
                     MessageBoxW(ventana1,L"Image uploaded successfully\nPress SCAN to diagnose...",L"Upload Image",MB_OK | MB_ICONINFORMATION);
                     CargarImagen(archivo);
                 }
            }
            if(wParam == bt6){
                  if (indiceSeleccionado != CB_ERR) {
                ShowWindow(control_camara,SW_SHOW);



                tipo_camara = indiceSeleccionado;

                  if (imagen) {
                    delete imagen;
                    imagen = nullptr;
                }

                InvalidateRect(ventana1, NULL, TRUE);

                 ShowWindow(v_camara,SW_HIDE);

                 cap.open(tipo_camara, cv::CAP_ANY);
                 if (!cap.isOpened()) {
                   MessageBox(hwnd, "Could not open the webcam.", "System Error", MB_OK | MB_ICONERROR);
                   PostQuitMessage(0);
                   break;
                 }

                band = 1;
                SetTimer(ventana1, 1, 33, NULL);
                InvalidateRect(ventana1, NULL, TRUE);
                ShowWindow(ventana1,SW_SHOW);

                } else {
                      MessageBox(hwnd, "Por favor seleccione una cámara válida.", "Warning", MB_OK | MB_ICONWARNING);
                 }
            }

            if(wParam == bt7){
                KillTimer(ventana1, 1);

                if (cap.isOpened()) {
                    cap.release();
                }

                band = 0;

                std::wstring rutaInicial = ObtenerRutaExe() + L"screen.jpg";
                CargarImagen(rutaInicial.c_str());

                ShowWindow(control_camara, SW_HIDE);
            }

if (LOWORD(wParam) == bt8)
            {
                if (cap.isOpened() && !currentFrame.empty())
                {
                    time_t ahora = time(0);
                    tm* ltm = localtime(&ahora);

                    std::wstring wRutaCarpeta = ObtenerRutaCarpetaAnalisis();
                    char rutaCarpetaA[MAX_PATH];
                    WideCharToMultiByte(CP_ACP, 0, wRutaCarpeta.c_str(), -1, rutaCarpetaA, sizeof(rutaCarpetaA), NULL, NULL);

                    char nombreArchivo[512];
                    sprintf(nombreArchivo, "%scaptura_%04d%02d%02d_%02d%02d%02d.jpg",
                            rutaCarpetaA,
                            1900 + ltm->tm_year, 1 + ltm->tm_mon, ltm->tm_mday,
                            ltm->tm_hour, ltm->tm_min, ltm->tm_sec);

                    if (cv::imwrite(nombreArchivo, currentFrame))
                    {
                        KillTimer(ventana1, 1);
                        cap.release();
                        band = 0;

                        MultiByteToWideChar(CP_ACP, 0, nombreArchivo, -1, archivo, MAX_PATH);
                        CargarImagen(archivo);

                        ShowWindow(control_camara, SW_HIDE);
                        ShowWindow(ventana1, SW_SHOW);

                        MessageBoxW(ventana1, L"Photograph captured and uploaded successfully!\nPress SCAN to diagnose...", L"Captura de MB", MB_OK | MB_ICONINFORMATION);

                        char mensajeLog[300];
                        sprintf(mensajeLog, "Foto guardada: %s", nombreArchivo);
                        AgregarResultado(mensajeLog);
                    }
                    else
                    {
                        MessageBox(ventana1, "The camera image could not be saved", "Error", MB_OK | MB_ICONERROR);
                    }
                }
                else
                {
                    MessageBox(ventana1, "The camera is not active or no frame is available.", "Aviso", MB_OK | MB_ICONWARNING);
                }
            }


        }


        break;


case WM_TIMER:
    if (wParam == 1) { // Timer de la cámara web
        if (cap.isOpened()) {
            cap >> currentFrame;
            if (!currentFrame.empty()) {
                InvalidateRect(ventana1, NULL, FALSE);
            }
        }
    }
else if (wParam == 2) {
    int w = 306;
    int h = 271;

    cv::Rect zonas[6] = {
        cv::Rect(0, 0, w, h),
        cv::Rect(w, 0, w, h),
        cv::Rect(w * 2, 0, w, h),
        cv::Rect(0, h, w, h),
        cv::Rect(w, h, w, h),
        cv::Rect(w * 2, h, w, h)
    };

    std::vector<std::string> nombresClases = {
        "IC_damage",
        "integrado",
        "battery_damage",
        "battery",
        "pwr",
        "ram slot",
        "c_pwr_damage",
        "c_pwr_ok",
        "capacitor",
        "c_sata_ok",
        "heatsink",
        "capacitor_ok",
        "screw in",
        "clue_ok",
        "socket cpu",
        "usb in",
        "power_damage",
        "power_ok",
        "screw_in_damage",
        "screw_in_ok",
        "socket_damage",
        "socket_ok",
        "usb_damage",
        "capacitor_damage"
    };

    if (enProcesoEscaneo) {
        if (animacionPaso == 0 && g_isModelLoaded) {
            todasLasCajas.clear();
            todasLasEtiquetas.clear();

            cv::Mat blob;
            cv::dnn::blobFromImage(imagenCompletaAnim, blob, 1.0 / 255.0,
                                   cv::Size(INPUT_WIDTH, INPUT_HEIGHT),
                                   cv::Scalar(0, 0, 0), true, false);
            g_yoloNet.setInput(blob);
            cv::Mat detecciones = g_yoloNet.forward();

            cv::Mat out(detecciones.size[1], detecciones.size[2], CV_32F, detecciones.ptr<float>());
            cv::transpose(out, out);

            float escalaX = (float)imagenCompletaAnim.cols / INPUT_WIDTH;
            float escalaY = (float)imagenCompletaAnim.rows / INPUT_HEIGHT;

            std::vector<cv::Rect> tempBoxes;
            std::vector<float> tempConfidences;
            std::vector<std::string> tempEtiquetas;

            for (int i = 0; i < out.rows; ++i) {
                cv::Mat scoresClases = out.row(i).colRange(4, out.cols);
                cv::Point classIdPoint;
                double maxScore;
                cv::minMaxLoc(scoresClases, 0, &maxScore, 0, &classIdPoint);

                if (maxScore > 0.35) {
                    int classId = classIdPoint.x;

                    if (classId >= 0 && classId < (int)nombresClases.size()) {
                        std::string etiquetaReal = nombresClases[classId];

                        float cx = out.at<float>(i, 0);
                        float cy = out.at<float>(i, 1);
                        float bw = out.at<float>(i, 2);
                        float bh = out.at<float>(i, 3);

                        int x = static_cast<int>((cx - bw / 2.0f) * escalaX);
                        int y = static_cast<int>((cy - bh / 2.0f) * escalaY);
                        int boxW = static_cast<int>(bw * escalaX);
                        int boxH = static_cast<int>(bh * escalaY);

                        tempBoxes.push_back(cv::Rect(x, y, boxW, boxH));
                        tempConfidences.push_back((float)maxScore);
                        tempEtiquetas.push_back(etiquetaReal);
                    }
                }
            }

            std::vector<int> indicesNMS;
            cv::dnn::NMSBoxes(tempBoxes, tempConfidences, 0.35f, 0.45f, indicesNMS);

            for (int idx : indicesNMS) {
                todasLasCajas.push_back(tempBoxes[idx]);
                todasLasEtiquetas.push_back(tempEtiquetas[idx]);
            }
        }

        if (animacionPaso < 6) {
            char bufferLog[64];
            sprintf(bufferLog, "Escaneando Top %d...", animacionPaso + 1);
            AgregarResultado(bufferLog);

            InvalidateRect(ventana1, NULL, FALSE);
            animacionPaso++;
        }
        else {
            KillTimer(ventana1, 2);
            enProcesoEscaneo = false;

            for (size_t i = 0; i < todasLasCajas.size(); ++i) {
                cv::rectangle(imagenCompletaAnim, todasLasCajas[i], cv::Scalar(0, 255, 0), 2);
                cv::putText(imagenCompletaAnim, todasLasEtiquetas[i],
                            cv::Point(todasLasCajas[i].x, std::max(15, todasLasCajas[i].y - 5)),
                            cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 255, 0), 1, cv::LINE_AA);
            }

            time_t ahora = time(0);
            tm* ltm = localtime(&ahora);
            int conteofinal = 0;

            std::wstring wRutaCarpeta = ObtenerRutaCarpetaAnalisis();
            char rutaCarpetaA[MAX_PATH];
            WideCharToMultiByte(CP_ACP, 0, wRutaCarpeta.c_str(), -1, rutaCarpetaA, sizeof(rutaCarpetaA), NULL, NULL);

            char nombreCompletoA[512];
            sprintf(nombreCompletoA, "%sresultado_%04d%02d%02d_%02d%02d%02d.jpg",
                    rutaCarpetaA,
                    1900 + ltm->tm_year, 1 + ltm->tm_mon, ltm->tm_mday,
                    ltm->tm_hour, ltm->tm_min, ltm->tm_sec);

            cv::imwrite(nombreCompletoA, imagenCompletaAnim);

            wchar_t nombreCompletoW[MAX_PATH];
            MultiByteToWideChar(CP_ACP, 0, nombreCompletoA, -1, nombreCompletoW, MAX_PATH);

            CargarImagen(nombreCompletoW);

            char logFinal[300];
            sprintf(logFinal, "Analisis primario completo");
            AgregarResultado(logFinal);

            std::map<std::string, int> conteoComponentes;
            for (const auto& etiqueta : todasLasEtiquetas) {
                conteoComponentes[etiqueta]++;
            }

            AgregarResultado("=== REPORTE DE COMPONENTES ===");
            for (const auto& par : conteoComponentes) {
                char lineaReporte[256];
                sprintf(lineaReporte, "%s: %d", par.first.c_str(), par.second);
                AgregarResultado(lineaReporte);
            }

            if(conteofinal == 0){
                AgregarResultado("No se han detectado defectos");
            }
            else{
                AgregarResultado("Se han encontrado defectos");
            }

            InvalidateRect(ventana1, NULL, FALSE);
        }
    }
}
    else {
                KillTimer(ventana1, 2);
                enProcesoEscaneo = false;

                for (size_t i = 0; i < todasLasCajas.size(); ++i) {
                    cv::rectangle(imagenCompletaAnim, todasLasCajas[i], cv::Scalar(0, 255, 0), 2);
                    cv::putText(imagenCompletaAnim, todasLasEtiquetas[i],
                                cv::Point(todasLasCajas[i].x, std::max(15, todasLasCajas[i].y - 5)),
                                cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 255, 0), 1, cv::LINE_AA);
                }


                InvalidateRect(ventana1, NULL, FALSE);
            }


    break;

case WM_DRAWITEM:
        {
            LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;
            if (dis->CtlType == ODT_BUTTON)
            {
                using namespace Gdiplus;
                Graphics g(dis->hDC);
                g.SetSmoothingMode(SmoothingModeAntiAlias);

                Rect rect(dis->rcItem.left, dis->rcItem.top,
                          dis->rcItem.right - dis->rcItem.left,
                          dis->rcItem.bottom - dis->rcItem.top);

                BOOL isClicked = (dis->itemState & ODS_SELECTED);
                Color bgColor = isClicked ? Color(8, 89, 201) : Color(62, 136, 240);

                SolidBrush brushBg(bgColor);
                g.FillRectangle(&brushBg, rect);

                Pen penBorder(Color(50, 180, 230), 2);
                g.DrawRectangle(&penBorder, rect.X, rect.Y, rect.Width, rect.Height);

                wchar_t text[256];
                GetWindowTextW(dis->hwndItem, text, 256);

                Font font(L"Calibri", 12, FontStyleBold);
                SolidBrush brushText(Color(255, 255, 255));
                StringFormat format;
                format.SetAlignment(StringAlignmentCenter);
                format.SetLineAlignment(StringAlignmentCenter);

                RectF rectF((REAL)rect.X, (REAL)rect.Y, (REAL)rect.Width, (REAL)rect.Height);
                g.DrawString(text, -1, &font, rectF, &format, &brushText);

                return TRUE;
            }
        }
        break;




        default:                      /* for messages that we don't deal with */
            return DefWindowProc (hwnd, message, wParam, lParam);
    }

    return 0;
}

LRESULT CALLBACK SplashProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    static Gdiplus::Image* imgSplash = NULL;
    switch (message) {
        case WM_CREATE:
            imgSplash = new Gdiplus::Image(L"resources/splash.jpg");
            break;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            if (imgSplash && imgSplash->GetLastStatus() == Gdiplus::Ok) {
                Gdiplus::Graphics g(hdc);
                g.DrawImage(imgSplash, 0, 0, 600, 380);
            }
            EndPaint(hwnd, &ps);
            break;
        }
        case WM_DESTROY:
            if (imgSplash) delete imgSplash;
            break;
        default:
            return DefWindowProc(hwnd, message, wParam, lParam);
    }
    return 0;
}

/*  Make the class name into a global variable  */
TCHAR szClassName[ ] = _T("CodeBlocksWindowsApp");

int WINAPI WinMain (HINSTANCE hThisInstance,
                     HINSTANCE hPrevInstance,
                     LPSTR lpszArgument,
                     int nCmdShow)
{
    HWND hwnd;
    MSG messages;
    WNDCLASSEX wincl;

    GdiplusStartupInput gdiplusStartupInput;
    GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, NULL);

    WNDCLASSEX splashClass = { 0 };
    splashClass.cbSize = sizeof(WNDCLASSEX);
    splashClass.lpfnWndProc = SplashProc;
    splashClass.hInstance = hThisInstance;
    splashClass.hCursor = LoadCursor(NULL, IDC_ARROW);
    splashClass.lpszClassName = "MdsSplash";
    RegisterClassEx(&splashClass);

    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);
    int w = 600, h = 380;

    HWND hwndSplash = CreateWindowEx(
        WS_EX_TOPMOST, "MdsSplash", NULL,
        WS_POPUP | WS_VISIBLE,
        (sw - w) / 2, (sh - h) / 2, w, h,
        NULL, NULL, hThisInstance, NULL
    );
    UpdateWindow(hwndSplash);

    DWORD startTick = GetTickCount();
    while (GetTickCount() - startTick < 1500) {
        MSG msg;
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        Sleep(10);
    }

    DestroyWindow(hwndSplash);
    UnregisterClass("MdsSplash", hThisInstance);


    wincl.hIcon = LoadIcon (hThisInstance, MAKEINTRESOURCE(128));
    wincl.hIconSm = LoadIcon (hThisInstance, MAKEINTRESOURCE(128));
    wincl.hInstance = hThisInstance;
    wincl.lpszClassName = szClassName;
    wincl.lpfnWndProc = WindowProcedure;
    wincl.style = CS_DBLCLKS;
    wincl.cbSize = sizeof (WNDCLASSEX);

    wincl.hIcon = LoadIcon (NULL, IDI_APPLICATION);
    wincl.hIconSm = LoadIcon (NULL, IDI_APPLICATION);
    wincl.hCursor = LoadCursor (NULL, IDC_ARROW);
    wincl.lpszMenuName = NULL;
    wincl.cbClsExtra = 0;
    wincl.cbWndExtra = 0;
    wincl.hbrBackground = (HBRUSH) COLOR_BACKGROUND;

    if (!RegisterClassEx (&wincl))
        return 0;

    ventana1 = CreateWindowEx (
           0,
           szClassName,
           _T("MDS AI SCRAP SCAN"),
           WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
           CW_USEDEFAULT,
           CW_USEDEFAULT,
           1280,
           720,
           HWND_DESKTOP,
           NULL,
           hThisInstance,
           NULL
           );
    ventana2 = CreateWindowEx (
           0,
           szClassName,
           _T("Acerca de"),
           WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
           CW_USEDEFAULT,
           CW_USEDEFAULT,
           480,
           370,
           HWND_DESKTOP,
           NULL,
           hThisInstance,
           NULL
           );
    v_camara = CreateWindowEx (
           0,
           szClassName,
           _T("Choose Camera"),
           WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
           CW_USEDEFAULT,
           CW_USEDEFAULT,
           360,
           180,
           HWND_DESKTOP,
           NULL,
           hThisInstance,
           NULL
           );

    control_camara = CreateWindowEx (0,szClassName,_T(""),WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            250,
            100,
            HWND_DESKTOP,
            NULL,
            hThisInstance,
            NULL
            );

    ShowWindow (ventana1, nCmdShow);
    ShowWindow (GetConsoleWindow(), SW_HIDE);

    while (GetMessage (&messages, NULL, 0, 0))
    {
        TranslateMessage(&messages);
        DispatchMessage(&messages);
    }

    return messages.wParam;
}
