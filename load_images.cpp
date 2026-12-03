struct ImageFiles {
    Texture *whiteImage;
};

Texture *getWhiteTexture(Arena *arena) {
    int dim = 32;
    int bytesPerPixel = 4;
    u32 *data = (u32 *)pushSize(&globalPerFrameArena, dim*dim*bytesPerPixel);

    u32 white = 0xFFFFFFFF;
    for(int y = 0; y < dim; ++y) {
        for(int x = 0; x < dim; ++x) {
            data[y*dim + x] = white;
        }
    }
    Texture *result = platform_loadImageFromData((u8 *)data, dim, dim, bytesPerPixel, arena);
    return result;

}

void loadImages(ImageFiles *imageFiles) {
    imageFiles->whiteImage = getWhiteTexture(&globalLongTermArena);
    global_white_image = imageFiles->whiteImage;
}