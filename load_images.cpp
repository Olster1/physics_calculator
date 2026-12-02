struct ImageFiles {
    Texture *whiteImage;
};

void loadImages(ImageFiles *imageFiles, TextureAtlas *textureAtlas) {
    // imageFiles->whiteImage = platform_loadImage("./assets/images/white.png", &globalLongTermArena);
    imageFiles->whiteImage = textureAtlas_getItemAsTexture(textureAtlas, "white.png", &globalLongTermArena);
    global_white_image = imageFiles->whiteImage;
}