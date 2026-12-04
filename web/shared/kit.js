// =============================================================================
// kit.js — Palco 3D comum às páginas novas (abertura, corrida): renderer, luzes, chão e pós-processamento
// -----------------------------------------------------------------------------
// É o mesmo "estúdio" do visualizador (viewer/main.js): fundo quase preto, luz principal quente com sombra
// suave, luz de recorte ciano por trás, ambiente (RoomEnvironment), chão escuro com GRADE PROCEDURAL no shader
// (linhas a cada voxel = 10 cm e mais fortes a cada metro, esmaecendo com a distância do foco), bloom que só
// "pega" o brilho HDR dos músculos e vinheta.
//
// O palco se ajusta ao tamanho do contêiner (ResizeObserver), e não à janela, para servir tanto a uma tela
// cheia (corrida) quanto a um painel (abertura).
// =============================================================================
import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';
import { RoomEnvironment } from 'three/addons/environments/RoomEnvironment.js';
import { EffectComposer } from 'three/addons/postprocessing/EffectComposer.js';
import { RenderPass } from 'three/addons/postprocessing/RenderPass.js';
import { UnrealBloomPass } from 'three/addons/postprocessing/UnrealBloomPass.js';
import { OutputPass } from 'three/addons/postprocessing/OutputPass.js';
import { ShaderPass } from 'three/addons/postprocessing/ShaderPass.js';
import { VignetteShader } from 'three/addons/shaders/VignetteShader.js';

export const BG = '#05070d';

/**
 * Cria o palco dentro de `container`.
 * @param {HTMLElement} container
 * @param {object} o  {shadowHalf: meia-largura da área com sombra [m], fogNear, fogFar, bloom, preserve (para fotos)}
 */
export function createStage(container, { shadowHalf = 3, fogNear = 6, fogFar = 22, bloom = true, preserve = false, fov = 38 } = {}) {
  const renderer = new THREE.WebGLRenderer({ antialias: true, preserveDrawingBuffer: preserve });
  renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
  renderer.toneMapping = THREE.ACESFilmicToneMapping;
  renderer.toneMappingExposure = 1.05;
  renderer.shadowMap.enabled = true;
  renderer.shadowMap.type = THREE.PCFSoftShadowMap;
  container.appendChild(renderer.domElement);

  const scene = new THREE.Scene();
  scene.background = new THREE.Color(BG);
  scene.fog = new THREE.Fog(BG, fogNear, fogFar);
  const pmrem = new THREE.PMREMGenerator(renderer);
  scene.environment = pmrem.fromScene(new RoomEnvironment(), 0.04).texture;
  scene.environmentIntensity = 0.45;

  const camera = new THREE.PerspectiveCamera(fov, 1, 0.02, 160);
  const controls = new OrbitControls(camera, renderer.domElement);
  controls.enableDamping = true;
  controls.dampingFactor = 0.08;
  controls.maxPolarAngle = Math.PI * 0.48;  // não deixa a câmera ir para baixo do chão

  scene.add(new THREE.HemisphereLight('#9fb7ff', '#05060a', 0.35));
  const key = new THREE.DirectionalLight('#fff4e8', 2.4);
  key.position.set(3, 6, 4);
  key.castShadow = true;
  key.shadow.mapSize.set(2048, 2048);
  Object.assign(key.shadow.camera, { left: -shadowHalf, right: shadowHalf, top: shadowHalf, bottom: -shadowHalf, near: 0.5, far: 30 });
  key.shadow.radius = 4;
  key.shadow.bias = -0.0004;
  scene.add(key, key.target);
  const rim = new THREE.DirectionalLight('#5fe3d0', 1.4);  // luz de recorte ciano, por trás
  rim.position.set(-4, 2.5, -3);
  scene.add(rim);

  // Chão com grade procedural (MeshStandardMaterial "remendado": continua recebendo luz e sombra).
  const groundMat = new THREE.MeshStandardMaterial({ color: '#0b0f1c', roughness: 0.95, metalness: 0.0, envMapIntensity: 0.2 });
  const gridUniforms = { uFocus: { value: new THREE.Vector2(0, 0) }, uReach: { value: 1.0 } };
  groundMat.onBeforeCompile = (shader) => {
    shader.uniforms.uFocus = gridUniforms.uFocus;
    shader.uniforms.uReach = gridUniforms.uReach;  // alcance da grade (1 = o do visualizador); maior para cenas largas
    shader.vertexShader = shader.vertexShader
      .replace('#include <common>', '#include <common>\nvarying vec2 vGridPos;')
      .replace('#include <worldpos_vertex>', '#include <worldpos_vertex>\nvGridPos = (modelMatrix * vec4(transformed, 1.0)).xz;');
    shader.fragmentShader = shader.fragmentShader
      .replace('#include <common>', '#include <common>\nvarying vec2 vGridPos;\nuniform vec2 uFocus;\nuniform float uReach;\n' +
        'float gridLine(vec2 p, float cell) { vec2 g = abs(fract(p / cell - 0.5) - 0.5) / fwidth(p / cell); return 1.0 - min(min(g.x, g.y), 1.0); }')
      .replace('#include <color_fragment>', `#include <color_fragment>
        float r = length(vGridPos - uFocus) / uReach;
        float minor = gridLine(vGridPos, 0.1) * 0.035 * exp(-pow(r / 1.8, 2.0));
        float major = gridLine(vGridPos, 1.0) * 0.16 * exp(-pow(r / 6.0, 2.0));
        diffuseColor.rgb += vec3(0.36, 0.48, 0.95) * max(minor, major);`);
  };
  const ground = new THREE.Mesh(new THREE.PlaneGeometry(240, 240), groundMat);
  ground.rotation.x = -Math.PI / 2;
  ground.receiveShadow = true;
  scene.add(ground);

  // Pós-processamento: bloom só nos brilhos HDR (limiar 1,6), saída com tone mapping e vinheta.
  const composer = new EffectComposer(renderer);
  composer.addPass(new RenderPass(scene, camera));
  const bloomPass = new UnrealBloomPass(new THREE.Vector2(1, 1), 0.8, 0.55, 1.6);
  bloomPass.enabled = bloom;
  composer.addPass(bloomPass);
  composer.addPass(new OutputPass());
  const vignette = new ShaderPass(VignetteShader);
  vignette.uniforms.offset.value = 1.05;
  vignette.uniforms.darkness.value = 1.25;
  composer.addPass(vignette);

  const stage = {
    renderer, scene, camera, controls, key, rim, ground, groundMat, gridUniforms, composer, container,
    width: 1, height: 1,
    /** Ajusta tudo ao tamanho atual do contêiner. */
    resize() {
      const w = Math.max(container.clientWidth, 1), h = Math.max(container.clientHeight, 1);
      stage.width = w; stage.height = h;
      renderer.setSize(w, h);
      composer.setSize(w, h);
      camera.aspect = w / h;
      camera.updateProjectionMatrix();
      for (const fn of stage.onResize) fn(w, h);
    },
    onResize: [],
    render() { controls.update(); composer.render(); },
    /**
     * Protege a vista contra arrasto sem querer (toque, trackpad): limita a órbita a um cone na frente da pista (nem por
     * trás, nem de cima, nem rente ao chão) e, `espera` ms depois de largar o mouse, faz a câmera voltar suavemente à
     * direção padrão `dir` (a distância e o alvo continuam por conta de quem move a câmera). Chamar `easeBack(dt)` a cada
     * quadro. Inspeção de 03/12, I5: o enquadramento "de quem arrastou" mostrava o fim da laje e o céu vazio.
     */
    guardOrbit(dir, espera = 3500) {
      controls.minPolarAngle = Math.PI * 0.12;
      controls.maxPolarAngle = Math.PI * 0.46;
      controls.minAzimuthAngle = -1.2;
      controls.maxAzimuthAngle = 1.2;
      const home = dir.clone().normalize(), off = new THREE.Vector3();
      let dragging = false, last = 0;
      controls.addEventListener('start', () => { dragging = true; });
      controls.addEventListener('end', () => { dragging = false; last = performance.now(); });
      stage.easeBack = (dt) => {
        if (dragging || !last || performance.now() - last < espera) return;
        off.copy(camera.position).sub(controls.target);
        const len = off.length();
        off.normalize().lerp(home, 1 - Math.exp(-dt * 1.6)).normalize().multiplyScalar(len);
        camera.position.copy(controls.target).add(off);
        if (off.clone().normalize().distanceTo(home) < 1e-3) last = 0;
      };
    },
    easeBack() {},
    /** Aponta a luz principal (e a grade) para (x, z): a sombra e o foco acompanham o assunto. */
    focus(x, z) {
      key.position.set(x + 3, 6, z + 4);
      key.target.position.set(x, 0, z);
      gridUniforms.uFocus.value.set(x, z);
    },
  };
  new ResizeObserver(() => stage.resize()).observe(container);
  stage.resize();
  return stage;
}
